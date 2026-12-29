"""Measure the 30 ms calibration chirps from Carson et al. (DAFx23).

Read only the initial probe in each local file. With --render, process identical
dry probes through both ZDLs in Ziddle. With no --render, reuse those renders.
"""
import argparse
import csv
from pathlib import Path
import subprocess
import sys

import numpy as np
from scipy import optimize, signal
from scipy.interpolate import interp1d
from scipy.ndimage import gaussian_filter1d
import soundfile as sf

FS = 44100
N = 1323
DT = N/FS
FREQ = np.fft.rfftfreq(N, 1/FS)
# Clock, Swirl77 RATE, StonePha RATE per color, seconds
CASES = [(9, 20, (0, 0), 25), (12, 50, (49, 48), 13.2), (3, 80, (73, 72), 6)]


def read(path, seconds):
    end = round(seconds*FS)
    audio, fs = sf.read(path, frames=end, always_2d=True)
    if fs != FS or len(audio) != end:
        raise ValueError(f'Expected at least {seconds} s at 44.1 kHz in {path}')
    return audio[:, 0]


def blocks(audio):
    # Split in the quiet interval immediately before each excitation.
    x = audio[1170:]
    return np.fft.rfft(x[:len(x)//N*N].reshape(-1, N))


def sweep_rate(db):
    # Find the lowest strong periodic component across the measured bands.
    idx = np.unique(np.geomspace(4, 300, 75).round().astype(int))
    x = db[:, idx].clip(-29, 13)
    x -= x.mean(axis=0)
    n = len(x)
    size = 1 << (16*n-1).bit_length()
    fft = np.fft.rfft(x*signal.windows.hann(n)[:, None], n=size, axis=0)
    power = (abs(fft)**2).sum(axis=1)
    peaks = signal.find_peaks(power)[0]
    rough = peaks[power[peaks] > .14*power[peaks].max()][0]/(size*DT)

    # Refine the period by matching spectra one cycle apart. Short recordings
    # are less reliable, especially when COLOR up takes almost 18 s per sweep.
    def cost(hz):
        delay = 1/(hz*DT)
        if delay >= n*.94:
            return 1e4
        i = int(delay)
        return np.mean((x[:n-i-1] - ((1-delay+i)*x[i:-1]+(delay-i)*x[i+1:]))**2)

    return optimize.minimize_scalar(cost, bounds=(rough*.80, rough*1.21),
                                    method='bounded', options={'xatol': 1e-8}).x


def notch(db):
    # Smooth on a log-frequency axis and pick the highest prominent dip.
    bands = 100*2.0**(np.arange(-65, 730)/100)
    smoothed = gaussian_filter1d(interp1d(FREQ, db)(bands), 6, axis=-1)
    track = np.full(len(db), np.nan)
    for i, frame in enumerate(smoothed):
        dips = signal.find_peaks(-frame, prominence=5)[0]
        dips = dips[(bands[dips] < 10000) & (frame[dips] < -5)]
        if len(dips):
            track[i] = bands[dips[-1]]
    return track


def analyze(audio, dry):
    db = (20*np.log10(abs(blocks(audio)/dry)+1e-10))[12:]
    hz = sweep_rate(db)
    cycles = int(len(db)*DT*hz)
    if cycles < 1:
        raise ValueError('Need a complete sweep')
    db = db[:round(cycles/(DT*hz))]
    dip = notch(db)
    # Use unresolved low dips only to locate the crest. Exclude them from
    # the frequency statistics and omit those stats if coverage is poor.
    log = np.log2(np.nan_to_num(dip, nan=70))
    phase = np.arange(len(db))*DT*hz
    crest = np.angle(np.mean((log-log.mean())*np.exp(2j*np.pi*phase)))/(2*np.pi)
    fraction = (phase-crest+.5) % 1
    distance = (np.arange(128)[:, None]/128-fraction+.5) % 1-.5
    weights = np.exp(-.5*(distance/max(.008, .44*DT*hz))**2)
    weights /= weights.sum(axis=1, keepdims=True)
    response = interp1d(FREQ, db)(np.geomspace(100, 10000, 129))
    mean = weights @ np.clip(response, -32, 12)
    coverage = np.isfinite(dip).mean()
    median = round(np.nanmedian(dip)) if coverage >= .99 else ''
    return [round(hz, 4), cycles, round(100*coverage, 1), median], mean


def compare(args):
    writer = csv.writer(sys.stdout, lineterminator='\n')
    writer.writerow(['clock', 'color', 'effect', 'rate', 'seconds', 'hz', 'cycles',
                     'dip_coverage_pct', 'median_upper_dip_hz', 'aligned_mae_db'])
    for clock, rate, stock, seconds in CASES:
        x = read(args.reference/'input_dry.wav', seconds)
        dry = blocks(x)
        probe = args.work/f'input-{clock}.wav'
        if args.render:
            sf.write(probe, x, FS, subtype='PCM_24')
        for c, color in enumerate(('DOWN', 'UP')):
            ref = args.reference/f'colour={c}_rate={clock}oclock.wav'
            stats, reference = analyze(read(ref, seconds), dry)
            writer.writerow([clock, color, 'Pedal', '', seconds, *stats, ''])
            for name, pos in [('StonePha', stock[c]), ('Swirl77', rate)]:
                target = args.work/f'{name}-{c}-{pos}.wav'
                if args.render:
                    zdl = args.stock if name == 'StonePha' else args.swirl
                    level = [] if name == 'StonePha' else ['--control', 'LEVEL=50']
                    subprocess.run([args.ziddle, 'effect', 'render', zdl, probe, target,
                                    '--model', 'ms-70cdr', '--firmware', args.firmware,
                                    '--control', f'COLOR={c}', '--control', f'RATE={pos}',
                                    *level], check=True, stdout=sys.stderr)
                stats, response = analyze(read(target, seconds), dry)
                diff = reference-response
                mae = np.mean(abs(diff-np.median(diff)))
                writer.writerow([clock, color, name, pos, seconds, *stats, round(mae, 3)])


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('reference', type=Path)
    p.add_argument('work', type=Path)
    p.add_argument('--render', action='store_true')
    p.add_argument('--ziddle', default='ziddle')
    p.add_argument('--firmware')
    p.add_argument('--stock')
    p.add_argument('--swirl')
    args = p.parse_args()
    if args.render and not (args.firmware and args.stock and args.swirl):
        p.error('--render requires --stock, --swirl and --firmware')
    args.work.mkdir(exist_ok=True, parents=True)
    compare(args)
