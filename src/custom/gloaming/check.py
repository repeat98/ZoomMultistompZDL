#!/usr/bin/env python3
"""Host checks for Gloaming: python3 check.py ZFX_INCLUDE_DIR [sound|safety]   (needs numpy and scipy)
sound: start, sides and flutter; safety: levels, timing, clicks, silence, restarts."""
import subprocess, sys, tempfile, pathlib, math, os
import numpy as np
HERE = pathlib.Path(__file__).parent; SR = 44100; MODES = ('HALL', 'PLATE', 'ROOM', 'SPACE'); DIV = (.25, 1/3, .375, .5, 2/3, .75, 1, 1.5, 2, 3, 4, 5, 6, 7, 8)
KNOB = dict(decay=0, mix=1, mode=2, pred=3, tone=4, mod=5, bass=6, sync=7); LONGEST = 71792*2/SR
def fits(t): return t if t <= LONGEST else fits(t/2)      # the pedal halves a note that is too long
tmp = pathlib.Path(tempfile.mkdtemp())
def build(inc):
    subprocess.run([sys.executable, HERE/'tables.py', '--check'], check=True)
    subprocess.run(['cc', '-O2', '-Wall', '-Wno-unknown-pragmas', '-DZFX_HAS_NOTE_GLYPHS=0', '-DZFX_HAS_FOOTSWITCH_MODES=0', '-I', inc, '-o', tmp/'host', HERE/'host.c', '-lm'], check=True)
def run(x, moves=(), bpm=120, env={}, info=False, **k):
    """the effect on x; moves: (seconds, knob name or bpm, position)"""
    v = dict(decay=50, mix=100, mode=0, pred=0, tone=60, mod=40, bass=75, sync=0); v.update(k)
    x = np.asarray(x, np.float32); x = x if x.ndim == 2 else np.stack([x, x], 1); x = x[:len(x)//16*16]; x.tofile(tmp/'i')
    r = subprocess.run([tmp/'host', tmp/'i', tmp/'o', str(bpm), *map(str, v.values()), *('%f=%s,%g' % (t, KNOB.get(n, n), p) for t, n, p in moves)], check=True, capture_output=True, text=True, env={**os.environ, **env})
    y = np.fromfile(tmp/'o', np.float32).reshape(-1, 2); assert np.isfinite(y).all()
    return (y, *map(float, r.stderr.split())) if info else y
db = lambda a: 20*math.log10(abs(a).max() + 1e-30)
# Reference at DECAY 2 s, TONE 100, BASS 50, MOD 0: ms from the hit to the first sound (1 % of the peak), to 10 % and to 50 % of the energy; dB of it in the first 50 ms
START = dict(HALL=(5.8, 9.6, 57.8, -3.3), PLATE=(2.7, 59.2, 159.7, -11.1), ROOM=(1.6, 69.6, 185.5, -12.3), SPACE=(10.5, 194.3, 362.8, -29.3)); FLAT = dict(decay=41, tone=100, bass=50, mod=0)
def hit(sides=(1, 1), **k): x = np.zeros((3*SR, 2)); x[0] = np.multiply(sides, .5); return run(x, **k).astype(float)
def start():
    for m, (first, t10, t50, e50) in enumerate(START.values()):
        y = hit(mode=m, **FLAT); a = abs(y).max(1); e = (y**2).sum(1).cumsum(); e /= e[-1]; at = lambda q: np.searchsorted(e, q)/SR*1000; f = np.argmax(a > .01*a.max())/SR*1000; early = 10*math.log10(e[SR//20] + 1e-15)
        print('%-5s first sound %.1f ms (reference %.1f), 10 %% of the energy at %.0f (%.0f), half at %.0f (%.0f), first 50 ms %.1f dB (%.1f)' % (MODES[m], f, first, at(.1), t10, at(.5), t50, early, e50))
        assert f < first + 8 and at(.1) < 1.6*t10 + 8 and .65 < at(.5)/t50 < 1.35 and abs(early - e50) < 6, MODES[m]
def sides():
    for m in range(4):
        for name, x, sign in (('left', (1, 0), 1), ('right', (0, 1), -1)):
            y = hit(x, mode=m, **FLAT)**2; a, b = (sign*10*math.log10(p[0]/p[1]) for p in (y.sum(0), y[int(.08*SR):SR//2].sum(0)))
            print('%-5s %s only: %.1f dB louder on its own side, %.1f dB from 80 to 500 ms' % (MODES[m], name, a, b)); assert 0 <= a <= 9 and b > -1, (MODES[m], name)
def flutter():
    """strongest repeat, 20 to 500 ms, in the level of the tail after short noise bursts; the reference has at most 0.07 with movement and 0.12 without"""
    g = np.random.default_rng(1); hits = [np.r_[g.uniform(-.7, .7, (132, 2)), np.zeros((int(2.3*SR), 2))] for _ in range(6)]
    for m in range(4):
        for d, mod, most in ((50, 40, .12), (65, 40, .12), (80, 40, .12), (50, 0, .2)):
            c = 0
            for x in hits: e = (run(x, mode=m, decay=d, mod=mod)[int(.4*SR):int(2.2*SR)].astype(float)**2).sum(1); e = 10*np.log10(e[:len(e)//110*110].reshape(-1, 110).mean(1) + 1e-24); t = np.arange(len(e)); e -= np.polyval(np.polyfit(t, e, 3), t); c = c + np.correlate(e, e, 'full')[len(e)-1:]
            c = c[8:200]/c[0]; print('%-5s DECAY %d MOD %d flutter %.2f at %.0f ms' % (MODES[m], d, mod, c.max(), (8 + c.argmax())*2.494)); assert c.max() < most, (MODES[m], d, mod)
def silent():
    z = np.zeros(2*SR)
    for m in range(4):
        a = db(run(z, mode=m)); b = db(run(z, mode=m, env={'NANS': '1'})); assert max(a, b) < -80
    print('old memory, even NaN, is silent: %.0f dBFS' % max(a, b))
def dry():
    x = np.random.default_rng(1).uniform(-1, 1, (SR, 2)).astype(np.float32); y = run(x, mix=0); assert np.array_equal(y, x[:len(y)])
    y = run(np.vstack([x]*3), mix=80, moves=[(.5, 'mix', 0)]); x = np.vstack([x]*3)[:len(y)]; assert np.array_equal(y[SR:], x[SR:]); print('MIX 0 is exact dry, also after a move')
def timing():
    x = np.zeros(12*SR); x[SR//2] = .5
    first = lambda y: (lambda a: np.argmax(a > .02*a.max()))(abs(y).max(1))/SR
    zero = first(run(x, mod=0, decay=0))
    for p in (1, 20, 200): e = first(run(x, mod=0, decay=0, pred=p)) - zero - p/1000; assert abs(e) < .001, (p, e)
    worst = 0
    for bpm in (60, 120, 200):
        for i, b in enumerate(DIV): e = first(run(x, mod=0, decay=0, sync=i+1, bpm=bpm)) - zero - fits(b*60/bpm); worst = max(worst, abs(e)); assert abs(e) < .0015, (bpm, i, e)
    print('pre-delay and all 15 SYNC steps at 60, 120, 200 BPM on time, worst %.2f ms' % (worst*1000))
def bounce():
    x = np.random.default_rng(5).uniform(-.3, .3, (6*SR, 2)); a = run(x, mod=0)[4*SR:].std()
    for gap in (.002, .005, .008): d = 20*math.log10(run(x, mod=0, moves=[(2, 'mode', 1), (2 + gap, 'mode', 0)])[4*SR:].std()/a); assert abs(d) < .5, (gap, d)
    print('MODE away and back within its fade: level the same within 0.5 dB')
def rustle():
    """above 3 kHz a 220 Hz sine has nothing of its own; dBFS while a knob jumps end to end"""
    from scipy.signal import butter, sosfilt
    x = .25*np.sin(2*np.pi*220*np.arange(6*SR)/SR); high = butter(6, 3000, 'high', fs=SR, output='sos')
    for m in range(4):
        r = {n: max(db(sosfilt(high, run(x, mode=m, **{n: a}, moves=[(4, n, b)]), axis=0)[4*SR:5*SR]) for a, b in ((0, 100), (100, 0))) for n in ('decay', 'mix', 'tone', 'mod', 'bass')}
        print('%-5s rustle of a knob jump, dBFS:' % MODES[m], ', '.join('%s %.0f' % q for q in r.items())); assert max(r.values()) < -60, MODES[m]
def clean():
    """harmonics 3, 5 and 7 of full-scale low notes"""
    t = np.arange(12*SR)/SR; w = np.blackman(4*SR)
    for m in range(4):
        worst = -200
        for f in (82.5, 110, 147, 196, 220): p = abs(np.fft.rfft(run(np.sin(2*np.pi*f*t), mode=m, mod=0)[-4*SR:, 0]*w))**2; near = lambda q: p[round(q*4)-6:round(q*4)+7].sum(); worst = max(worst, 10*math.log10(sum(near(h*f) for h in (3, 5, 7))/near(f)))
        print('%-5s full-scale low notes: harmonics %.0f dB' % (MODES[m], worst)); assert worst < -45, MODES[m]
def clicks():
    x = .25*np.sin(2*np.pi*220*np.arange(6*SR)/SR); step = lambda y: abs(np.diff(y, axis=0)).max()
    for m in range(4):
        for name, a, b in [('decay', 0, 100), ('decay', 100, 0), ('mix', 0, 100), ('mix', 100, 0), ('pred', 0, 200), ('pred', 200, 0), ('tone', 0, 100), ('tone', 100, 0), ('mod', 0, 100), ('mod', 100, 0), ('bass', 0, 100), ('bass', 100, 0), ('sync', 0, 5), ('sync', 5, 0), ('sync', 3, 9), ('bpm', 120, 171), ('mode', m, (m+1) % 4)]:
            k = {'mode': m, 'mix': 60}; k.update({name: a} if name != 'bpm' else {'sync': 5})
            y = run(x, moves=[(4, name, b)], **k); i = int(3.9*SR); before = step(y[3*SR:i]); end = dict(k); end.update({name: b} if name != 'bpm' else {}); after = step(run(x, **end)[4*SR:]) if name != 'bpm' else before
            now = step(y[i:int(4.6*SR)]); assert now < 2*max(before, after), (MODES[m], name, a, b, before, after, now)
    print('no clicks on any knob, mode or tempo jump')
def loud():
    n = 60*SR; g = np.random.default_rng(2); t = np.arange(n)/SR; tail = np.zeros(120*SR)
    for m in range(4):
        h = run(np.r_[1., np.zeros(6*SR)], decay=100, mode=m, tone=100, bass=100, mod=0)[:, 0]; F = abs(np.fft.rfft(h, 2**19)); f = np.fft.rfftfreq(2**19, 1/SR)[F.argmax()]
        for name, s in (('noise', g.uniform(-1, 1, n)), ('sine %.1f Hz' % f, np.sin(2*np.pi*f*t)), ('square', np.sign(np.sin(2*np.pi*f*t + .1)))):
            y, most, least = run(np.r_[s, tail], info=True, decay=100, mode=m, tone=100, bass=100, mod=0 if name != 'noise' else 100, moves=[(60.5, 'decay', 0)] if name == 'square' else ())
            e = db(y[-SR:]); r = db(y[61*SR:62*SR]); print('%-5s %-13s peak %.2f, memory %.2f, smallest %.1e, 1 s after %.0f dB, 120 s after %.0f dB' % (MODES[m], name, abs(y).max(), most, least, r, e))
            assert abs(y).max() <= 4 and most < 16 and least > 1.2e-38 and e < -100
def restarts():
    x = np.random.default_rng(3).uniform(-.5, .5, 4*SR); x[2*SR:] = 0
    y = run(x, decay=80, env={'RESTART': '2.5'}); assert db(y[int(2.51*SR):]) < -80; print('restart in a tail: %.0f dBFS after it' % db(y[int(2.51*SR):]))
    for m in range(4):                                       # a pre-delay longer than what was recorded since the restart
        for t in (2.512, 2.52, 2.6): _, _, least = run(np.random.default_rng(3).uniform(-.5, .5, 8*SR), mode=m, mod=0, decay=10, info=True, env={'RESTART': '2.5'}, moves=[(t, 'sync', 15)]); assert least > 1.2e-38, (MODES[m], t, least)
        _, _, least = run(np.random.default_rng(3).uniform(-.5, .5, 4*SR), mode=m, mod=100, info=True, moves=[(2, 'mode', (m+1) % 4)]); assert least > 1.2e-38, (MODES[m], least)     # host.c watches the sway
    print('restart, then a long pre-delay at once, and MODE at MOD 100: no denormals, no line read past its end')
    x[2*SR:] = x[:2*SR]; a, b = run(x), run(x, env={'BLOCK': '16'}); d = db(a - b) - db(a); assert d < -90; print('blocks of 8 and 16 differ by %.0f dB' % d)
if __name__ == '__main__':
    build(sys.argv[1]); what = sys.argv[2] if len(sys.argv) > 2 else ''
    if what != 'sound': silent(); dry(); timing(); bounce(); rustle(); clean(); clicks(); loud(); restarts(); print('safety: all passed')
    if what != 'safety': start(); sides(); flutter(); print('sound: all passed')
