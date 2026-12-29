"""Reproduce the desktop checks from this folder with the SDK include directory."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np
from scipy import signal

FS = 44100
DEFAULT = [3, 89, 65, 12, 12, 25, 50, 1, 185]


def run(exe, frames, x, k=DEFAULT, *events):
    x = np.asarray(x, dtype='f')
    if x.ndim == 1:
        x = np.repeat(x[:, None], 2, axis=1)
    proc = subprocess.run([exe, *map(str, k), *events], input=x.tobytes(),
                          stdout=subprocess.PIPE, check=True,
                          env=dict(os.environ, FRAMES=str(frames)))
    y = np.frombuffer(proc.stdout, dtype='f').reshape(x.shape)
    assert np.isfinite(y).all()
    return y


def exercise(exe, frames):
    def play(x, k=DEFAULT, *events):
        return run(exe, frames, x, k, *events)

    rng = np.random.default_rng(24)
    x = rng.uniform(-.12, .12, (FS, 2)).astype('f')
    anti = np.column_stack((x[:, 0], -x[:, 0]))
    assert np.array_equal(play(anti), anti)
    assert np.array_equal(play(x, [3, 100, 0, 0, 0, 50, 50, 1, 185]), x)
    assert not play(np.zeros_like(x)).any()
    assert np.allclose(play(x[:, ::-1])-x[:, ::-1], play(x)-x, atol=2e-7)
    late = x.copy()
    late[:4096] = 0
    assert np.array_equal(play(late, DEFAULT, '0:9=0'), late)
    hit = np.zeros_like(x)
    hit[4096] = .6
    for p in range(16):
        k = [p, 0, 100, 0, 0, 50, 50, 1, 185]
        wet = play(hit, k)-hit
        for c in range(2):
            peaks = signal.find_peaks(abs(wet[:, c]), height=.037, distance=30)[0]
            assert len(peaks) == 4, (p, c, peaks)
            ms = (peaks-4096)/44.1
            if 4 <= p <= 7:
                assert np.allclose(np.diff(ms), [6, 10, 22, 38][p-4], atol=.05)
            if p == 3:
                assert np.allclose(ms, [[37, 108, 149, 255], [59, 87, 181, 219]][c], atol=.5)
    assert np.array_equal(play(hit), play(hit, DEFAULT, '4608:9=0', '32768:9=1'))
    k = [0, 86, 100, 0, 0, 0, 50, 2, 1]
    for ms in [1, 53, 127, 255]:
        k[8] = ms
        y = (play(hit, k)-hit)[:, 0]
        at = np.argmax(abs(y))
        repeat = at+round(ms*44.1)
        assert np.max(abs(y[repeat-2:repeat+3])) > .05
    # Pattern changes should keep a sounding tail. Stress repeated program changes too.
    switched = play(hit, DEFAULT, '12000:0=9', '16000:0=15', '20000:7=2',
                    '24000:8=99', '30000:7=0', '36000:6=100')
    assert np.std(switched[13000:16000]) > 1e-5
    print(frames, 'frames: all patterns, comb spacing, stereo, bypass, echo timing and changes passed')


def measure(exe):
    f = np.array([20, 70, 100, 500, 1000, 2500, 4000, 5000, 6000, 6500, 7000])
    x = (.5*np.sin(2*np.pi*f[:, None]*np.arange(FS//3)/FS)).astype('f').ravel()
    for lo, hi in [(0, 0), (100, 0), (0, 100)]:
        k = [0, 0, 100, lo, hi, 0, 50, 1, 185]
        wet = run(exe, 8, x, k)[:, 0]-x
        db = 20*np.log10(np.std(wet.reshape(len(f), -1)[:, -8820:], axis=1)*np.sqrt(2)/.5)
        if lo == hi == 0:
            flat = db
            assert np.max(abs(flat[:9]-flat[4])) < 1 and -4 < flat[-1]-flat[4] < 1
        else:
            assert -11 < (db-flat)[0 if lo else -1] < -9
        print('cuts', lo, hi, 'gain in dB', db.round(2))
    # Interrupted pink noise in the 500 Hz third-octave band. Fit the
    # averaged power decay in 50 ms bins from -5 to -35 dB, then extrapolate.
    limits = 500*2**(np.array([-1., 1.])/6)
    sos = signal.butter(4, limits, fs=FS, btype='bandpass', output='sos')
    for mode in [1, 0]:
        bins = []
        for seed in range(7):
            f = np.fft.rfftfreq(2*FS, 1/FS)
            z = np.fft.rfft(np.random.default_rng(seed).standard_normal(FS*2))
            z[(f < limits[0]) | (f > limits[1])] = 0
            x = np.fft.irfft(z/np.sqrt(1+f))
            x = np.pad(.155*x/np.std(x), (0, 7*FS))
            k = [3, 100, 100, 0, 0, 25, 50, mode, 185]
            wet = run(exe, 8, x, k)-x[:, None]
            y = signal.sosfilt(sos, wet, axis=0)
            bins.append((y[2*FS:]**2).mean(axis=-1).reshape(-1, 2205).mean(axis=1))
        db = 10*np.log10(1e-25+np.mean(bins, axis=0))
        db -= db[:2].mean()
        t = np.arange(len(db))*.05
        fit = (db < -5) & (db > -35)
        rt = -60/np.polyfit(t[fit], db[fit], 1)[0]
        print(['Medium', 'Long'][mode], 'T30 estimate in seconds', round(rt, 3))
        assert (3 < rt < 4) if mode else (.7 < rt < 2)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        host = Path(tmp)/'host'
        san = ['-fsanitize=undefined,address', '-fno-sanitize-recover=all'] if '--sanitize' in sys.argv else []
        subprocess.run(['cc', '-std=c11', '-O2', '-ffp-contract=off', '-Wno-pointer-to-int-cast',
                        *san, '-DZFX_HOST', '-DZFX_HAS_NOTE_GLYPHS=0',
                        '-DZFX_HAS_FOOTSWITCH_MODES=0', '-I', sys.argv[1],
                        Path(__file__).with_name('host.c'), '-lm', '-o', host], check=True)
        for block in (8, 16):
            exercise(host, block)
        measure(host)
