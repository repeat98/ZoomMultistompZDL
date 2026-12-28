#!/usr/bin/env python3
"""Host checks for T-Res: filter, delay times, bounded screams, silence, DC. Run: python3 check.py ZFX_INCLUDE_DIR [sound] [screams] [moves] [safety] (needs numpy)"""
import subprocess, sys, tempfile, pathlib
from concurrent.futures import ThreadPoolExecutor
import numpy as np
HERE = pathlib.Path(__file__).parent; SR = 44100
tmp = pathlib.Path(tempfile.mkdtemp())
subprocess.run(['cc', '-O2', '-w', '-DZFX_HOST', '-DZFX_HAS_NOTE_GLYPHS=0', '-DZFX_HAS_FOOTSWITCH_MODES=0', '-I', sys.argv[1], '-o', tmp/'host', HERE/'host.c', '-lm'], check=True)
ORDER = ('cut', 'reso', 'time', 'prog', 'weave', 'cross', 'split', 'mod', 'rate'); count = iter(range(10**9))
def run(x, events=(), **knobs):
    """cut, time, rate 0..100; prog 0..7; the rest -100..100. Returns the output and checks that no state broke."""
    k = dict(cut=100, reso=0, time=50, prog=4, weave=0, cross=0, split=0, mod=0, rate=25) | knobs
    x = np.asarray(x, np.float32); x = x if x.ndim == 2 else np.stack([x, x], 1); x = x[:len(x)//8*8]
    i, o = (tmp/f'{next(count)}' for _ in 'io'); x.tofile(i)
    pos = [k[n] + (100 if n in ('reso', 'weave', 'cross', 'split', 'mod') else 0) for n in ORDER]
    e = subprocess.run([tmp/'host', i, o, '120', *map(str, pos), *events], check=True, capture_output=True, text=True).stderr.split()
    y = np.fromfile(o, np.float32).reshape(-1, 2); i.unlink(); o.unlink()
    assert e[3] == '0' and np.isfinite(y).all(), ('broken', knobs, e)
    run.denormal = int(e[1]); return y
def db(v): return float(20*np.log10(abs(v) + 1e-12))
def tone(hz, seconds=1, level=.02): return level*np.sin(2*np.pi*hz*np.arange(int(seconds*SR))/SR)
def gain(hz, **k): x = tone(hz); y = run(x, **k)[:, 0]; return db(np.std(y[SR//2:])/np.std(x[SR//2:]))
def click(seconds, at=.5): x = np.zeros(int(seconds*SR)); i = int(at*SR); x[i:i+44] = .3*np.hanning(44); return x
def loudest(y): f = abs(np.fft.rfft(y*np.hanning(len(y)))); return np.argmax(f)*SR/len(y)
def sound():
    print('open filter:', ' '.join('%d Hz %.1f' % (h, gain(h)) for h in (40, 100, 1000, 5000, 10000)), 'dB'); assert abs(gain(1000)) < .5
    a, b = gain(2000, cut=50), gain(4000, cut=50); print('CUT 50, one octave: %.1f dB' % (b - a)); assert -26 < b - a < -19
    print('RESO 80 at the cutoff against 0: %.1f dB' % (gain(700, cut=50, reso=80) - gain(700, cut=50)))
    x = click(3)
    for prog, lo, hi in ((4, 3, 500), (5, 3, 1000)):
        for t in (30, 60, 100):
            d = abs(run(x, prog=prog, time=t, weave=40)[:, 0] - run(x, prog=prog, time=t)[:, 0]); got = (np.argmax(d) - .5*SR)/SR*1000 - .5
            want = lo*(hi/lo)**(t/100); print('PROG %d TIME %3d: %.1f ms (want %.1f)' % (prog, t, got, want)); assert abs(got - want) < 1 + .01*want
    for t in (20, 50, 80):                                              # reverb: 60 dB in TIME's seconds
        y = run(click(8), prog=6, time=t, weave=30)[:, 0]; e = np.cumsum(y[::-1]**2)[::-1]; e = 10*np.log10(e/e[SR//2+3000]+1e-15)
        i5, i25 = (np.argmax(e < v) for v in (-5, -25)); print('REV 1 TIME %d: T60 %.2f s (set to %.2f)' % (t, 3*(i25-i5)/SR, .3*20**(t/100)))
def screams():
    rng = np.random.default_rng(1)
    n = .1*rng.standard_normal((SR, 2)); n = np.concatenate([n, np.zeros((5*SR, 2))])
    y = run(n, cut=45, reso=-100); print('RESO -100: %.0f Hz at %.2f peak' % (loudest(y[-2*SR:, 0]), abs(y[-SR:]).max())); assert loudest(y[-2*SR:, 0]) < 80 and abs(y[-SR:]).max() > .05
    y = run(n, cut=60, reso=100); print('RESO +100: %.0f Hz at %.2f peak' % (loudest(y[-2*SR:, 0]), abs(y[-SR:]).max()))
    def level(at):
        return db(np.sqrt(np.mean(run(n, cut=70, reso=20, time=50, prog=at[0], weave=at[1])[-SR:]**2)))
    W = (-100, -80, -60, -40, 40, 60, 80, 100)
    with ThreadPoolExecutor(4) as ex: L = list(ex.map(level, [(p, w) for p in range(8) for w in W]))
    for prog in range(8):                                               # how soon each program screams
        r = dict(zip(W, L[8*prog:])); print('PROG %d level 4 s after noise, WEAVE:' % prog, '  '.join('%+d %.0f' % i for i in r.items()))
def moves():
    rng = np.random.default_rng(2); n = .1*rng.standard_normal(3*SR)
    def corner(y): f = abs(np.fft.rfft(y[SR:] * np.hanning(len(y)-SR)))**2; h = np.arange(len(f))*SR/(len(y)-SR); return (f*h).sum()/f.sum()
    y = run(n, cut=45, split=50); print('SPLIT +50: brightness left %.0f, right %.0f Hz' % (corner(y[:, 0]), corner(y[:, 1]))); assert corner(y[:, 1]) > 1.5*corner(y[:, 0])
    y = run(n, cut=45); assert np.array_equal(y[:, 0], y[:, 1]); print('SPLIT 0, CROSS 0: both sides equal')
    for c in (25, 50, 75, 100):                                         # filters against each other: a narrow band, then a scream
        y = run(np.concatenate([n, np.zeros(2*SR)]), cut=60, reso=20, cross=c); f = abs(np.fft.rfft(y[SR:3*SR, 0]*np.hanning(2*SR)))**2; top = np.argmax(f)
        print('CROSS +%d: peak at %.0f Hz holds %.0f %% of the power, %.0f dB 1.5 s after the noise' % (c, top/2, 100*f[max(0, top-60):top+60].sum()/f.sum(), db(np.std(y[-SR//2:, 0]))))
    x = tone(300, 2, .2)
    for c in (0, -50, -100):                                            # one filter shaking the other: new partials
        y = run(x, cut=45, reso=40, split=20, cross=c)[SR:SR+SR//2, 0]; f = abs(np.fft.rfft(y*np.hanning(len(y))))**2; k = 150
        print('CROSS %d: %.1f %% of the power is not the note' % (c, 100*(1 - f[k-5:k+6].sum()/f.sum())))
    y = run(n, cut=40, mod=60, rate=37); e = np.array([np.sqrt((y[i:i+1024]**2).mean(0)) for i in range(SR//2, len(y)-1024, 1024)]); r = np.corrcoef(e.T)[0, 1]
    print('MOD +60: the two sides sweep apart, correlation %.2f' % r); assert r < 0
    s = np.where(np.arange(3*SR) % SR < SR//4, 1, .05); y = run(n*s, cut=30, mod=-60, rate=0)
    a, b = (corner(np.concatenate([np.zeros(SR), y[i:i+8192, 0]])) for i in (2*SR+2000, 2*SR+30000)); print('MOD -60: brightness %.0f Hz on the hit, %.0f Hz between' % (a, b)); assert a > 1.5*b
def safety():
    assert abs(run(np.zeros(4*SR), prog=5, time=100, weave=30)).max() < 1e-6; print('old memory is silent')
    def wild(seed):
        r = np.random.default_rng(seed); k = {o: int(r.integers(0, 101)) if o in ('cut', 'time', 'rate') else int(r.integers(-100, 101)) for o in ORDER}; k['prog'] = seed % 8
        ev = ['%.2f:%d=%d' % (.3*j, q, r.integers(0, 8 if q == 3 else 101)) for j in range(1, 12) for q in [int(r.integers(0, 9))]]
        y = run(1.0*np.sign(np.sin(2*np.pi*90*np.arange(4*SR)/SR)) * (np.arange(4*SR) < 3*SR), ev, **k); return abs(y).max(), abs(y[SR:].mean(0)).max(), run.denormal, k
    with ThreadPoolExecutor(4) as ex: res = list(ex.map(wild, range(240)))
    print('240 random settings, full-scale square wave: peak %.2f, DC %.3f, denormals %d' % tuple(max(r[i] for r in res) for i in range(3))); assert max(r[0] for r in res) < 1.5
if __name__ == '__main__':
    for part in sys.argv[2:] or ('sound', 'screams', 'moves', 'safety'): globals()[part]()
