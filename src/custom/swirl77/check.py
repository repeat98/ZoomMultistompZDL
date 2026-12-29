"""Run the Swirl77 entry point on a desktop. Pass the Ziddle C include directory."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

import numpy as np


def exercise(exe, frames):
    def play(x, r=50, c=0, level=50, *events):
        result = subprocess.run([exe, str(r), str(c), str(level), *events],
                                input=x.astype('f').tobytes(), stdout=subprocess.PIPE,
                                env=dict(os.environ, FRAMES=str(frames)), check=True)
        y = np.frombuffer(result.stdout, 'f').reshape(x.shape)
        assert np.isfinite(y).all()
        return y

    rng = np.random.default_rng(77)
    # A two-second window on the 25-second sweep starts in the bass.
    # Excite the lower octaves explicitly alongside broadband noise.
    t = np.arange(88200)[:, None] / 44100
    x = (.11*np.sin(2*np.pi*t*[65, 220]) + rng.uniform(-.09, .09, (88200, 2))).astype('f')
    zero = np.zeros_like(x)
    for c in (0, 1):
        for r in (0, 20, 50, 80, 100):
            y = play(x, r, c)
            assert not play(zero, r, c).any()
            assert np.std(y-x) > .04
            assert np.array_equal(play(x[:, ::-1], r, c), y[:, ::-1])
            assert not play(x*[1, 0], r, c)[:, 1].any()
            assert not play(x, r, c, 0)[1024:].any()
            assert np.allclose(play(x, r, c, 100)[1024:], y[1024:]*2)
            v = play(x, r, c, 50, '8192:3=0', '32768:3=1')
            assert np.array_equal(v[9216:32768], x[9216:32768])
            assert np.array_equal(v[33792:], y[33792:])
            burst = zero.copy()
            burst[:5000] = x[:5000]*5
            assert np.max(abs(play(burst, r, c)[-1000:])) < 1e-5
        # Probe both moving notches with spaced impulses. At noon the upper
        # dip should pass through 1 kHz about halfway through each half-cycle.
        period = 44100 / (.390 if c else .612)
        probe = np.zeros((int(period*3), 2), 'f')
        peaks = []
        for t in (0.25, 0.50, 1.25, 1.50, 2.25, 2.50):
            probe[round(period*t)] = 0.5
        response = play(probe, 50, c)
        for i in np.flatnonzero(probe[:, 0]):
            h = abs(np.fft.rfft(response[i:i+2048, 0], 8192))
            dips = np.where((h[1:-1] < h[2:]) & (h[1:-1] < h[:-2]) & (h[1:-1] < .09))[0]+1
            assert len(dips) == 2, (c, i, dips)
            peaks.append(dips[-1]*44100/8192)
        assert all(925 < f < 1220 for f in peaks[::2]), peaks
        target = 7100 if c else 4200
        assert all(.86*target < f < 1.14*target for f in peaks[1::2]), peaks
    # Switch all controls repeatedly, including intermediate rates and full level.
    events = [f'{t}:{knob}={rng.integers(maximum+1)}' for t in range(0, len(x), 256)
              for knob, maximum in enumerate([100, 1, 100, 1])]
    z = play(x*5, 0, 1, 100, *events)
    assert np.max(abs(z)) < 8
    print(f'{frames} frames OK. Stereo, bypass, level, sweep, decay and moving controls.')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        exe = Path(work)/'host'
        subprocess.run(['cc', '-std=c11', '-O2', '-Wno-pointer-to-int-cast', '-DZFX_HOST',
                        '-DZFX_HAS_NOTE_GLYPHS=0', '-DZFX_HAS_FOOTSWITCH_MODES=0',
                        '-I', sys.argv[1], Path(__file__).with_name('host.c'), '-lm',
                        '-o', exe], check=True)
        for block in (8, 16):
            exercise(exe, block)
