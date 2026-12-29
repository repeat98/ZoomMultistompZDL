"""Test Tide23's SDK entry and compare the wet response with factory plots."""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import tempfile

import numpy as np


FS = 44100
DEFAULT = [1, 58, 90, 1, 78, 62, 26, 35, 50]


def play(exe, frames, x, controls=DEFAULT, *events):
    x = np.asarray(x, dtype='f')
    proc = subprocess.run([exe, *map(str, controls), *events], input=x.tobytes(),
                          stdout=subprocess.PIPE, check=True,
                          env=dict(os.environ, FRAMES=str(frames)))
    y = np.frombuffer(proc.stdout, dtype='f').reshape(x.shape)
    assert np.isfinite(y).all()
    return y


def exercise(exe, frames):
    def run(x, controls=DEFAULT, *events):
        return play(exe, frames, x, controls, *events)

    rng = np.random.default_rng(23)
    x = rng.uniform(-.09, .09, (FS, 2)).astype('f')
    silence = np.zeros_like(x)
    anti = np.column_stack((x[:, 0], -x[:, 0]))
    assert np.array_equal(run(anti), anti)
    assert np.array_equal(run(x, [1, 58, 90, 1, 78, 0, 26, 35, 50]), x)
    assert not run(silence).any()
    # Dry stereo through bypass and no new sends once the switch has settled.
    delayed = x.copy()
    delayed[:4096] = 0
    assert np.array_equal(run(delayed, DEFAULT, '0:9=0'), delayed)
    y = run(x)
    assert np.allclose(run(x[:, ::-1])-x[:, ::-1], y-x, atol=2e-7)
    assert np.std((y-x)[:, 0]-(y-x)[:, 1]) > .002
    hit = silence.copy()
    hit[2048] = .06
    for mode in [0, 1]:
        for r in range(4):
            k = [r, 0, 0, mode, 90, 90, 20, 0, 50]
            wet = run(hit, k)-hit
            t = (np.argmax(abs(wet), axis=0)-2048)*1000/FS
            if mode:
                # The second line sees the output of the first one.
                b = [24.98, 49.95, 161.68, 202.11][r]
                a = b*19/30.75
                target = [a+b, a]
                assert wet[2048:2048+int(a*FS/1000)-3, 1].max() == 0
            else:
                target = [49.95, 99.90, 202.11, 404.21][r]
                assert np.array_equal(wet[:, 0], wet[:, 1])
            assert np.max(abs(t-target)) < .65, (mode, r, t)
            k[1] = 100
            fast = (np.argmax(abs(run(hit, k)-hit), axis=0)-2048)*1000/FS
            assert np.max(abs(fast-np.array(target)/2.497)) < .65, fast
            print(frames, ['Echo', 'Verb'][mode], r, 'L/R ms', t.round(2), fast.round(2))
    # Leave a gap with no new sends. Existing repeats should continue to ring out.
    hit[2050:3072] = x[2050:3072]
    off = run(hit, DEFAULT, '4096:9=0', '32768:9=1')
    assert np.max(abs(off[5000:12000])) > .0001
    assert np.array_equal(run(hit), off)
    reset = run(hit, DEFAULT, '4096:0=3', '16384:3=0', '24000:0=1')
    assert not reset[4800:].any()
    k = [2, 42, 98, 1, 92, 76, 24, 44, 40]
    w = run(x, k)
    k[7] = 0
    assert np.std(w-run(x, k)) > .005
    k[6] = 100
    static = run(x, k)
    k[6] = 0
    assert np.array_equal(static, run(x, k))
    print(frames, 'frames: dry, send, timing, bypass, transitions and modulation passed')


def measure(exe, path):
    # Approximate readings from the service manual, p.6. Each row is
    # normalized to 500 Hz. These are calibration targets, not a holdout.
    f = np.array([50, 100, 200, 500, 1000, 1500, 2000, 2500, 3000, 3500, 4000, 4500, 5000])
    curves = [
        (0, 100, .05, [-3.8, -.5, 0, 0, 0, 0, 0, -.2, -1, -2.5, -4.2, -6.3, -8.7]),
        (3, 0, .05, [-3.8, -.5, 0, 0, 0, -1.6, -3.7, -6.1, -9, -12, -15.5, -20.3, -25.5]),
        (0, 100, .005, [-3.8, -.8, 0, 0, 1.3, 1.9, 2.1, 2.4, 2.4, 2.2, 1.8, 1.1, 0]),
        (3, 0, .005, [-3.8, -.8, 0, 0, 0, 0, -.8, -2.8, -5.8, -8.7, -12, -15.1, -18.3])]
    rows = []
    for r, d, amplitude, target in curves:
        k = [r, d, 0, 0, 100, 100, 0, 0, 50]
        sine = amplitude*np.sin(2*np.pi*f[:, None]*np.arange(FS)/FS)
        x = np.repeat(sine.reshape(-1, 1), 2, axis=1).astype('f')
        wet = (play(exe, 8, x, k)-x)[:, 1].reshape(len(f), -1)
        level = 20*np.log10(np.std(wet[:, -8820:].astype(float), axis=1))
        level -= level[3]
        err = level-target
        print(50 << r, amplitude, '4 kHz', round(level[10], 2),
              'dB, mean absolute error through 4 kHz', round(abs(err[:11]).mean(), 2))
        assert np.mean(abs(err[:11])) < 1.1
        for hz, ref, got in zip(f, target, level):
            rows.append([50 << r, d, amplitude, hz, ref, round(got, 2), round(got-ref, 2)])
    if path:
        with open(path, 'w', newline='') as stream:
            out = csv.writer(stream, lineterminator='\n')
            out.writerow(['range_ms', 'delay', 'peak_fs', 'Hz', 'plot_dB', 'model_dB', 'error_dB'])
            out.writerows(rows)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk_include', type=Path)
    parser.add_argument('--csv', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp)/'host'
        options = ['-fsanitize=undefined,address', '-fno-sanitize-recover=all'] if args.sanitize else []
        subprocess.run(['cc', '-std=c11', '-O2', '-ffp-contract=off', '-Wno-pointer-to-int-cast',
                        *options, '-DZFX_HOST', '-DZFX_HAS_NOTE_GLYPHS=0',
                        '-DZFX_HAS_FOOTSWITCH_MODES=0', '-I', args.sdk_include,
                        Path(__file__).with_name('host.c'), '-lm', '-o', exe], check=True)
        for block in (8, 16):
            exercise(exe, block)
        measure(exe, args.csv)
