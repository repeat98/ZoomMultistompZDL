#!/usr/bin/env python3
"""Host checks for Ferric: timing, SYNC, bounded runaway, exact dry, silence. Run: python3 check.py ZFX_INCLUDE_DIR"""
import subprocess, sys, tempfile, pathlib
import numpy as np
HERE = pathlib.Path(__file__).parent; SR = 44100
tmp = pathlib.Path(tempfile.mkdtemp())
subprocess.run(['python3', HERE/'tables.py', '--check'], check=True)
subprocess.run(['cc', '-O2', '-Wall', '-Wno-unknown-pragmas', '-DZFX_HAS_NOTE_GLYPHS=0', '-DZFX_HAS_FOOTSWITCH_MODES=0', '-I', sys.argv[1], '-o', tmp/'host', HERE/'host.c', '-lm'], check=True)
def run(x, fb=40, mix=100, time=340, rec=50, sync=0, pre=0, wow=0, age=50, heads=0, bpm=120):
    x = np.asarray(x, np.float32); x = x if x.ndim == 2 else np.stack([x, x], 1); x = x[:len(x)//8*8]
    x.tofile(tmp/'i'); subprocess.run([tmp/'host', tmp/'i', tmp/'o', str(bpm), *map(str, (fb, mix, time, rec, sync, pre, wow, age, heads))], check=True)
    return np.fromfile(tmp/'o', np.float32).reshape(-1, 2)
def burst(seconds, at=.5, hz=1000, level=.25):
    x = np.zeros(int(seconds*SR)); n = int(.02*SR); i = int(at*SR); x[i:i+n] = level*np.sin(2*np.pi*hz*np.arange(n)/SR)*np.hanning(n); return x
def arrival(x, y): return np.argmax(np.correlate(y, x[int(.5*SR):int(.52*SR)], 'valid')) / SR - .5
if __name__ == '__main__':
    x = burst(6)
    for t in (0, 340, 990):
        ms = arrival(x, run(x, time=t, fb=0)[:, 0])*1000; print('TIME %4d -> %.1f ms' % (t+10, ms)); assert abs(ms-(t+10)) < 1.5
    for s, beats in ((1, .25), (2, 1/3), (4, .5), (6, .75), (7, 1), (8, 1.5), (10, 3), (15, 8)):
        ms = arrival(x, run(x, sync=s, fb=0)[:, 0])*1000; want = beats*500 if beats*500 < 175736/44.1 else beats*250; print('SYNC %2d at 120 -> %.1f ms (want %.1f)' % (s, ms, want)); assert abs(ms-want) < 1.5
    for h, ratios in enumerate(((1,), (1.89,), (2.735,), (1, 1.89), (1.89, 2.735), (1, 2.735), (1, 1.89, 2.735))):
        for sync, first in ((0, .2), (4, .25)):                         # the first playing head lands on TIME or the note
            y = abs(run(x, time=190, sync=sync, fb=0, heads=h)[:, 0]); y = np.convolve(y, np.hanning(300), 'same')
            for r in ratios:
                want = .51 + first*r/ratios[0]; i = int((want-.03)*SR); got = (i + np.argmax(y[i:i+int(.06*SR)]))/SR; assert abs(got-want) < .003, (h, sync, r, got, want)
            loud = y > .1*y.max(); assert np.sum(np.diff(loud.astype(int)) == 1) == len(ratios), (h, sync)
    print('HEADS: first head on TIME or SYNC, the others at 1 : 1.89 : 2.735')
    y = run(np.zeros(4*SR)); assert abs(y).max() < 1e-4, abs(y).max(); print('old tape silent: %.0f dBFS' % (20*np.log10(abs(y).max()+1e-12)))
    y = run(x, mix=0); assert np.array_equal(y[:, 0], x[:len(y)].astype(np.float32)); print('MIX 0 is exact dry')
    for rec, heads in ((100, 0), (0, 6)):                               # the quietest and the loudest runaway
        y = run(burst(20), fb=100, rec=rec, pre=1, wow=100, age=100, time=90, heads=heads); assert np.isfinite(y).all() and abs(y).max() < 4; print('runaway bounded at %.2f' % abs(y).max())
    def repeats(fb):
        y = run(burst(12), fb=fb, time=490)[:, 0]; return [round(float(20*np.log10(abs(y[int((.5+.5*k)*SR):int((.6+.5*k)*SR)]).max()+1e-9)), 1) for k in range(1, 9)]
    for fb in (0, 20, 40, 60, 80, 90, 100): print('F.B', fb, 'repeats dB', repeats(fb))
