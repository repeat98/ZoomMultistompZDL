"""Desktop tests for Fall910 0.20. No hardware, presets or audio files needed."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np

FS = 44100
DEFAULT = [47, 48, 65, 2, 50, 40, 0, 14, 50]


def run(exe, block, x, k=DEFAULT, *events):
    x = np.asarray(x, dtype='f')
    if x.ndim == 1:
        x = np.repeat(x[:, None], 2, axis=1)
    proc = subprocess.run([exe, *map(str, k), *events], input=x.tobytes(),
                          stdout=subprocess.PIPE, check=True,
                          env=dict(os.environ, FRAMES=str(block)))
    y = np.frombuffer(proc.stdout, dtype='f').reshape(x.shape)
    assert np.isfinite(y).all()
    return y


def exercise(exe, block):
    def play(x, k=DEFAULT, *events):
        return run(exe, block, x, k, *events)

    rng = np.random.default_rng(910)
    x = rng.uniform(-.12, .12, (FS, 2)).astype('f')
    x[:4096] = 0
    anti = np.column_stack((x[:, 0], -x[:, 0]))
    hit = np.zeros_like(x)
    hit[FS//2] = .25
    for mode in range(4):
        k = DEFAULT.copy()
        k[6] = mode
        assert np.array_equal(play(anti, k), anti)
        assert np.array_equal(play(x, k, '0:9=0'), x)
        assert not play(np.zeros_like(x), k).any()
        y = play(x, k)
        wet = y-x
        assert np.max(abs(wet[:, 0]-wet[:, 1])) < 2e-7
        assert np.allclose(play(x[:, ::-1], k)-x[:, ::-1], wet, atol=1e-7)
        tail = play(hit, k, '22688:9=0', '36000:9=1')-hit
        assert abs(tail[22800:]).max() > .001
        k[2] = 0
        assert np.array_equal(play(x, k), x)
    for i, pos in enumerate([150, 0, 0, 0, 0, 100, 1, 0, 100]):
        k = DEFAULT.copy()
        if i in (7, 8):
            k[6] = i-6
        orig = play(x, k)
        k[i] = pos
        assert np.max(abs(play(x, k)-orig)) > .0001, i
    for mode in (0, 1):
        times = []
        for pos in range(16 if mode else 3):
            k = [50, 0, 100, 2 if mode else pos, 50, 40, mode, pos, 50]
            wet = (play(hit, k)-hit)[:, 0]
            idx = np.argmax(abs(wet))
            times.append((idx-FS//2)/44.1)
            assert np.max(abs(wet[idx+256:])) < .001
            if mode:
                k[0], k[3], k[4] = 150, 0, 100
                assert np.array_equal((play(hit, k)-hit)[:, 0], wet)
        target = .29+np.arange(16)*7.643 if mode else [24.24, 54.78, 84.33]
        print(block, 'frames', 'fixed' if mode else 'pitch', np.round(times, 3))
        assert np.max(np.abs(np.array(times)-target)) < .12
    edits = ['4096:0=0', '4480:4=0', '5248:3=0', '5312:3=1', '12000:0=150',
             '14000:4=100', '15616:3=2', '16800:1=100', '21504:5=100',
             '22000:6=1', '22016:6=3', '23456:6=2', '24960:6=1', '25008:7=2',
             '28032:2=0']
    moved = play(x, DEFAULT, *edits)
    assert np.max(abs(moved)) < 1.13
    assert np.max(abs(moved[-1024:]-x[-1024:])) < 1e-6


def measure(exe):
    def wet(x, k):
        x = x.astype('f')
        return run(exe, 8, x, k)[:, 0]-x

    def sine(f, n=FS, amp=.22):
        return amp*np.sin(2*np.pi*f*np.arange(n)/FS)

    db = []
    for hz in [20, 100, 500, 1000, 2500, 4000, 6000, 8000, 9000, 10000, 11000, 11500, 12000]:
        x = sine(hz)
        y = wet(x, [50, 0, 100, 0, 50, 40, 0, 0, 50])
        db.append(20*np.log10(np.std(y[20000:39500])/np.std(x[20000:39500])))
    ref = [-3.08, -.14, .01, 0, -.11, -.32, -.86, -1.89, -2.71, -3.92, -5.89, -7.29, -9.07]
    rel = np.array(db)-db[3]
    assert np.max(np.abs(rel-ref)) < .45
    print('Unity, dB relative to 1 kHz', np.round(rel, 2))
    for raw, fine in [(0, 50), (25, 42), (44, 89), (47, 50), (50, 9),
                      (50, 50), (50, 100), (62, 75), (100, 33), (150, 50)]:
        ratio = (4950+100*raw+fine)/10000
        y = wet(sine(517, 2*FS), [raw, 0, 100, 0, fine, 40, 0, 0, 50])
        mag = abs(np.fft.rfft(y[-65536:]*np.hanning(65536), FS*10))
        hz = np.argmax(mag)/10
        print('Ratio', ratio, '517 Hz peak', hz)
        assert abs(hz-517*ratio) < 1+abs(1-ratio)*33500/2048

    x = np.zeros(FS)
    start = FS//2
    ramp = np.sin(np.linspace(0, np.pi/2, 166))**2
    window = np.r_[ramp, np.ones(991), ramp[::-1]]
    x[start:start+1323] = sine(517, 1323, .1)*window
    for fb, expected in [(48, -2.93), (50, -2.57), (67, -.02), (68, .11)]:
        y = wet(x, [50, fb, 100, 2, 50, 40, 0, 14, 50])[start:]
        a, b = [np.linalg.norm(y[j-1350:j+1350]) for j in (4380, 8100)]
        gain = 20*np.log10(b/a)
        print(fb, 'feedback, repeat gain dB', round(gain, 3))
        assert abs(gain-expected) < .1 and gain*expected > 0
    # Alternating rates create a symmetric pair of strong sidebands.
    y = wet(sine(1001, 2*FS, .1), [50, 0, 100, 0, 50, 40, 2, 0, 75])
    mag = abs(np.fft.rfft(y[-FS:]*np.hanning(FS)))
    for hz in [851, 1151]:
        assert mag[hz-2:hz+3].max() > mag.max()*.35
    peaks = []
    for amp in [.02, .10, .20]:
        y = wet(sine(1001, 2*FS, amp), [150, 0, 100, 0, 50, 40, 3, 0, 50])
        peaks.append(np.argmax(abs(np.fft.rfft(y[-FS:]*np.hanning(FS)))))
    print('Envelope dominant frequencies', peaks)
    assert 1010 < peaks[0] < 1065 and 1160 < peaks[1] < 1240 and 1350 < peaks[2] < 1450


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
