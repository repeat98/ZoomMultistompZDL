#!/usr/bin/env python3
"""Compares SweepFlt on this computer with ref.c, its exact model; about 90 s.
Run: python3 check.py ZFX_INCLUDE_DIR   (needs numpy, scipy, soundfile)"""
import subprocess, sys, tempfile, pathlib, os
import numpy as np
from scipy.signal import butter, sosfiltfilt, sosfilt
HERE = pathlib.Path(__file__).parent; SR = 44100; TMP = pathlib.Path(tempfile.mkdtemp())
KN = dict(freq=0, reso=1, type=2, env=3, lfo=4, rate=5, drive=6, decay=7, shape=8, bpm=9, on=10)
OFF = dict(freq=62, reso=0, type=2, env=100, lfo=0, rate=107, drive=0, decay=50, shape=0)     # nothing moves
GRIT, LADR, LP24, BP24, HP24, NT24, LP12, BP12, HP12, NT12 = 0, 1, 2, 6, 10, 14, 18, 22, 26, 30
REF, HOST = str(TMP/'ref'), str(TMP/'host')
UNCLEAN = []                                                                                # runs that left a denormal, NaN or oversized value in memory
db = lambda a: 20 * np.log10(np.abs(a) + 1e-12)
def run(host, x, moves=(), bpm=120, os_=8, **k):
    x = np.asarray(x, np.float32); x = x if x.ndim == 2 else np.stack([x, x], 1); x = x[:len(x)//8*8]
    p = {**OFF, **k}; x.tofile(TMP/'i')
    r = subprocess.run([host, TMP/'i', TMP/'o', str(bpm), *(str(p[n]) for n in list(KN)[:9]), *('%g:%d=%d' % (t, KN[n], v) for t, n, v in moves)], check=True, env={**os.environ, 'OS': str(os_)}, stderr=subprocess.PIPE, text=True)
    if host == HOST and r.stderr != 'denormal 0 broken 0\n': UNCLEAN.append((k, r.stderr))
    return np.fromfile(TMP/'o', np.float32).reshape(-1, 2).astype(float)
t_ = lambda s: np.arange(int(s * SR)) / SR
sine = lambda f, s, dbfs: 10**(dbfs/20) * np.sin(2*np.pi*f*t_(s))
hz = lambda p: 27.5 * 2**(p/12)
pos = lambda f: int(round(12*np.log2(f/27.5)))
rms = lambda y: np.sqrt(np.mean(np.square(y)))

THIRDS = np.array([62, 125, 250, 500, 750, 1000, 1333, 2000, 4000, 8000, 16000])
def response(host, at=THIRDS, **k):
    x = np.zeros(SR); x[4410] = .01; y = run(host, x, **k)[:, 0] / .01
    H = np.abs(np.fft.rfft(y, 2**18)); f = np.fft.rfftfreq(2**18, 1/SR); i = 200 + np.argmax(H[200:int(16000/SR*2**18)])
    return db(np.interp(at, f, H)), f[i], db(H[i])
def spectrum(y, f0):
    """Harmonic levels and everything that is not a harmonic, over whole periods (f0 must have whole periods in 1 s)."""
    s = np.abs(np.fft.rfft(y[-SR:] * np.blackman(SR))) / (0.42 * SR / 2); s[:3] = 0; used = np.zeros(len(s), bool); h = []
    for n in range(1, int(SR/2/f0) + 1): a = slice(max(0, n*f0-3), n*f0+4); h.append(s[a].max()); used[a] = True
    used[:20] = True; return np.array(h), np.sqrt(np.sum(s[~used]**2) / 1.73)
def cutoff_track(y, probe=6000, amp=.001, ms=1.0):
    """Cutoff over time from how far a quiet probe tone sinks in LP24 at RESO 0."""
    z = y * np.exp(-2j*np.pi*probe*np.arange(len(y))/SR); w = np.hanning(int(ms*2*SR/1000)|1); w /= w.sum()
    a = np.clip(2*np.abs(np.convolve(z, w, 'same'))/amp, 1e-7, .9999)
    return np.tan(np.pi*probe/SR) / (1/a**2 - 1)**.125                    # warped; hz_of undoes it
def hz_of(g, os_=8): return g * SR / np.pi                                 # shortcut: right for an oversampled filter below 6 kHz, compare hosts with each other
def env_track(host, level_db, seconds=1.0, on=.3, off=None, **k):
    """Left: a square wave whose size is steady (drives the follower). Right: the probe. The follower hears the louder side."""
    x = np.zeros((int(seconds*SR), 2)); a, b = int(on*SR), int((off or seconds)*SR)
    x[a:b, 0] = 10**(level_db/20) * np.sign(np.sin(2*np.pi*100*np.arange(b-a)/SR + .01)); x[:, 1] = .001*np.sin(2*np.pi*6000*np.arange(len(x))/SR)
    return track(run(host, x, **k)[:, 1])
def track(y):
    a = np.abs(np.convolve(y*np.exp(-2j*np.pi*6000*np.arange(len(y))/SR), np.hanning(89)/44, 'same'))*2/.001
    return 6000 / (1/np.clip(a, 1e-7, .99999)**2 - 1)**.125
def rise(v, a, b): i = np.argmax(v > a); return (np.argmax(v > b) - i) / SR
def lfo_track(host, seconds=4, **k):
    y = run(host, .001*np.sin(2*np.pi*6000*t_(seconds)), **k); return np.log2(track(y[:, 0])), np.log2(track(y[:, 1]))
def click(host, knob, a, b, freq=440, **k):
    """Energy above 6 kHz in the 10 ms round a knob jump against the same before it, dBFS."""
    y = run(host, .25*np.sin(2*np.pi*220*t_(1.5)), moves=[(.75, knob, b)], **{'freq': pos(freq), 'reso': 40, knob: a, **k})[:, 0]
    h = sosfilt(butter(6, 6000, 'high', fs=SR, output='sos'), y); i = int(.75*SR); return db(np.abs(h[i-20:i+1500]).max()), db(np.abs(h[i-3000:i-100]).max())
def loop():
    import soundfile as sf; return sf.read(HERE/'samples/dry.wav')[0]

DEFAULT = dict(freq=60, reso=35, type=2, env=135, lfo=20, rate=111, drive=40, decay=40, shape=0)
LOOPS = {'default': {}, 'RESO 0': dict(reso=0), 'RESO 100': dict(reso=100), 'DRIVE 0': dict(drive=0), 'DRIVE 100': dict(drive=100), 'LADR': dict(type=1), 'GRIT': dict(type=0), 'BP24': dict(type=6), 'HP24': dict(type=10), 'NT24': dict(type=14)}
JUMPS = [('freq', 20, 90), ('freq', 90, 20), ('reso', 0, 100), ('type', 2, 10), ('type', 18, 2), ('type', 2, 0), ('drive', 0, 100), ('lfo', 0, 100), ('env', 100, 200), ('shape', 0, 4)]
def env_times(host, d):
    r = np.log2(env_track(host, -12, seconds=2.0, on=.9, off=None, env=150, freq=24, decay=d)); lo, hi = np.median(r[30000:38000]), np.median(r[-6000:-2000])
    up = rise(r[38000:], lo+.1*(hi-lo), lo+.9*(hi-lo))
    tail = 1 + 4*.010*300**(d/100); f = np.log2(env_track(host, -12, seconds=1+tail, on=.05, off=1.0, env=150, freq=24, decay=d)); f = f[SR:]
    lv = (f - np.log2(110))/3; e = .25*lv/(2-lv)                             # undo 2e/(e+.25) to reach the follower itself
    i, j = np.argmax(e < .125), np.argmax(e < .046); return 1000*up, 1000*(j-i)/SR/np.log(.125/.046)
def rate(host, p, bpm=120):
    want = bpm/60/[.25,1/3,.375,.5,2/3,.75,1,1.5,2,3,4,5,6,7,8][p-101] if p > 100 else .05*400**(p/100)
    s = max(2.5, 2.6/want); l, _ = lfo_track(host, s, lfo=25, rate=p, freq=pos(880), bpm=bpm); m = l[3000:-3000]; m = m - .5*(m.max()+m.min()); up = [i for i in np.nonzero((m[:-1] < 0) & (m[1:] >= 0))[0]]
    up = [i for n, i in enumerate(up) if n == 0 or i - up[n-1] > .3*SR/want]; return SR*(len(up)-1)/(up[-1]-up[0]) if len(up) > 1 else 0.0
def step(host): l, _ = lfo_track(host, 2, lfo=25, rate=107, shape=4, freq=pos(880)); m = l[int(.9*SR):int(1.1*SR)]; lo, hi = m.min(), m.max(); return rise(m, lo+.1*(hi-lo), lo+.9*(hi-lo))
def ringout(host, t, f):
    x = np.zeros(6*SR); n = SR//2; x[:n] = np.sin(2*np.pi*f*np.arange(n)/SR); y = np.abs(run(host, x, type=t, reso=100, freq=pos(f), drive=100)[n:]).max(1); return (np.nonzero(y > 1e-4)[0].max(initial=0))/SR

def check(host):
    bad = []
    def say(name, ok, text): print('PASS' if ok else 'FAIL', name, text); bad.extend([] if ok else [name])
    for f0 in (200, 988):
        for t in (0, 1, 2, 6, 10, 14, 18, 22, 26, 30, 4, 8, 12, 16):
            for r in (0, 50, 90):
                at = f0*2.0**np.array([-2, -1, -.5, .5, 1, 2]); a, fa, pa = response(host, at, type=t, reso=r, freq=pos(f0)); b, fb, pb = response(REF, at, type=t, reso=r, freq=pos(f0))
                m = (b > -60); e = np.abs(a-b)[m].max(); pk = abs(pa-pb) if r and t < 3 or t in (18,) and r else 0
                if e > 1 or pk > 1.5: say('response', False, 'type %d RESO %d at %d Hz: %.1f dB off, peak %.1f dB off' % (t, r, f0, e, pk))
    say('response', 'response' not in bad, 'within 1 dB (peaks 1.5) at two cutoffs')
    for d in (0, 25, 50, 100):
        for t in (2, 1, 0):
            for l in (-24, -12, 0):
                g = [db(rms(run(h, sine(988, 1.5, l), type=t, reso=100, drive=d)[-SR//2:, 0])) for h in (host, REF)]; e = g[0]-g[1]
                if abs(e) > 1.5: say('resonance limiting', False, 'type %d DRIVE %d %d dBFS: %+.1f dB' % (t, d, l, e))
    say('resonance limiting', 'resonance limiting' not in bad, 'level at the cutoff within 1.5 dB')
    for d in (0, 25, 50, 100):
        h = [spectrum(run(q, sine(110, 2, -12), freq=114, drive=d)[:, 0], 110)[0] for q in (host, REF)]; thd = [100*np.sqrt(np.sum(v[1:]**2))/v[0] for v in h]
        say('drive %d' % d, abs(thd[0]-thd[1]) <= max(.1, .15*thd[1]) and abs(db(h[0][0])-db(h[1][0])) < 1, 'THD %.2f %% (reference %.2f), level %+.1f dB' % (*thd, db(h[0][0])-db(h[1][0])))
    for d, lim in ((25, -58), (50, -48), (100, -40)): h, a = spectrum(run(host, sine(3001, 2, -6), freq=114, drive=d)[:, 0], 3001); v = db(a)-db(h[0]); say('aliasing at DRIVE %d' % d, v < lim, '%.0f dB (limit %d)' % (v, lim))
    for f, d, lim in ((5003, 50, -48), (7001, 50, -48), (5003, 100, -31), (7001, 100, -24)):     # DRIVE 100 is a known weakness of 2x; the limit only keeps it from getting worse
        h, a = spectrum(run(host, sine(f, 2, -6), freq=114, drive=d)[:, 0], f); v = db(a)-db(h[0]); say('aliasing of %d Hz at DRIVE %d' % (f, d), v < lim, '%.0f dB (limit %d)' % (v, lim))
    for d in (40, 100):
        g = [[db(spectrum(run(q, sine(110, 2, l), freq=114, drive=d)[:, 0], 110)[0][0])-l for l in (-40, -12, 0)] for q in (host, REF)]
        say('drive %d level' % d, np.abs(np.subtract(*g)).max() < 1, 'at -40, -12, 0 dBFS in: %+.1f %+.1f %+.1f dB (reference %+.1f %+.1f %+.1f)' % (*g[0], *g[1]))
    for l in (-30, -12, 0): a, b = (np.median(env_track(h, l, env=150, freq=24)[-9000:-2000]) for h in (host, REF)); say('envelope at %d dBFS' % l, abs(np.log2(a/b)) < .1, '%.0f Hz (reference %.0f)' % (a, b))
    for d in (0, 50, 100): a, b = env_times(host, d), env_times(REF, d); say('DECAY %d' % d, abs(a[0]-b[0]) < max(.6, .15*b[0]) and abs(a[1]/b[1]-1) < .1, 'rise %.1f ms fall %.0f ms (reference %.1f, %.0f)' % (*a, *b))
    for p in (0, 50, 100, *range(101, 116)): a, b = rate(host, p), rate(REF, p); say('RATE %d' % p, abs(a/b-1) < .01, '%.3f Hz (reference %.3f)' % (a, b))
    a = rate(host, 107, 90); say('RATE 107 at 90 BPM', abs(a/1.5-1) < .01, '%.3f Hz' % a)
    for s in (0, 1, 2, 3, 4, 6, 7, 10):
        (a, ar), (b, br) = lfo_track(host, 2, lfo=30, rate=107, shape=s, freq=pos(880)), lfo_track(REF, 2, lfo=30, rate=107, shape=s, freq=pos(880)); w = slice(4000, -4000)
        e = max(np.percentile(np.abs(a-b)[w], 97), np.percentile(np.abs(ar-br)[w], 97)); say('SHAPE %d' % s, e < .12, '%.2f octaves from the reference' % e)
    for s in (5, 11): a, b = lfo_track(host, 4, lfo=30, rate=104, shape=s, freq=pos(880)); w = slice(4000, -4000); c = np.corrcoef(a[w], b[w])[0, 1]; say('S&H %d' % s, (c > .99 if s == 5 else abs(c) < .75) and np.std(a[w]) > .3, 'left/right %.2f, spread %.2f octaves' % (c, np.std(a[w])))
    for j in JUMPS: a, _ = click(host, *j); b, _ = click(REF, *j); say('jump %s %d>%d' % j, a < max(b + 6, -50), '%.0f dBFS above 6 kHz (reference %.0f)' % (a, b))
    x = .25*np.sin(2*np.pi*220*t_(1.5)); y = run(host, x, moves=[(.5, 'on', 0), (1, 'on', 1)], **{**DEFAULT, 'lfo': 0})[:, 0]; h = sosfilt(butter(6, 6000, 'high', fs=SR, output='sos'), y)
    say('bypass', np.abs(y[int(.6*SR):int(.9*SR)] - x[int(.6*SR):int(.9*SR)]).max() < 1e-6 and max(np.abs(h[int(a*SR)-20:int(a*SR)+1500]).max() for a in (.5, 1)) < 3e-3, 'dry is exact and both switches are clean')
    l, _ = lfo_track(host, 4, lfo=30, rate=107, shape=1, freq=pos(880), moves=[(2, 'bpm', 90)]); d = np.abs(l[200:] - l[:-200])[4000:-4000]; m = l[int(2.05*SR):-3000] - np.log2(880); up = np.nonzero((m[:-1] < 0) & (m[1:] >= 0))[0]
    say('tempo 120 to 90 BPM', d.max() < .15 and abs(SR/(up[-1]-up[0])*round((up[-1]-up[0])/SR*1.5)/1.5-1) < .02, 'cutoff moves at most %.2f octaves in 4.5 ms (steady 1/4: 0.04), then 1.5 Hz' % d.max())
    for t in (2, 1, 0, 6, 10, 18):
        at = np.array([2000, 6000, 8000, 11000]); a, b = (response(q, at, type=t, reso=50, freq=pos(4000))[0] for q in (host, REF)); say('highs type %d' % t, np.abs(a-b).max() < 2, '4 kHz cutoff, at 2, 6, 8, 11 kHz: ' + ' '.join('%+.1f' % v for v in a-b) + ' dB from the reference')
    pink = np.fft.rfft(np.random.default_rng(1).normal(size=4*SR)); pink[1:] /= np.sqrt(np.arange(1, len(pink))); pink[0] = 0; pink = np.fft.irfft(pink); pink *= .1/pink.std()
    for first in (2, 18):
        v = [db(rms(run(host, pink, type=first + i % 16, freq=48, reso=35))) for i in range(17)]; dip = max(min(v[i//4*4], v[i//4*4+4]) - v[i] for i in range(16))
        say('morph from type %d' % first, dip < 2, 'no step is more than %.1f dB below both of its neighbour types' % dip)
    good = sine(220, 3, -12); clean = run(host, good, **DEFAULT)
    for bad_value in (np.nan, np.inf, -np.inf, 1e20):
        x = np.stack([good, good], 1); x[SR//2, 1] = bad_value; y = run(host, x, **DEFAULT); z = run(host, x, moves=[(0, 'on', 0), (1, 'on', 1)], **DEFAULT)
        say('one input sample of %g' % bad_value, np.isfinite(y).all() and np.abs(y-clean)[SR:].max() < 1e-3 and np.isfinite(z[SR:]).all(), 'engaged: the same as without it half a second later; bypassed: fine when switched on')
    for n, x, k in (('HP12 after a burst', np.r_[np.random.default_rng(0).uniform(-1, 1, 8000), np.zeros(5*SR)], dict(type=26, freq=114, reso=60, drive=50)), ('HP12 at defaults', np.r_[np.full(4000, .5), np.zeros(SR)], {**DEFAULT, 'type': 26}),
                    ('HP24 after DC', np.r_[np.ones(2*SR), np.zeros(5*SR)], {**DEFAULT, 'type': 10, 'reso': 90, 'drive': 60}), ('NT24 after DC', np.r_[np.ones(2*SR), np.zeros(5*SR)], {**DEFAULT, 'type': 14})):
        before = len(UNCLEAN); run(host, x, **k); say('denormals, ' + n, len(UNCLEAN) == before, UNCLEAN[-1][1].strip() if len(UNCLEAN) > before else 'none in memory')
    y = run(host, np.zeros(2*SR), **{**DEFAULT, 'reso': 100, 'drive': 100}); say('silence', np.abs(y[SR:]).max() < 1e-5, '%.0f dBFS' % db(np.abs(y[SR:]).max()))
    for t in (0, 1, 2): s = ringout(host, t, 110); say('ring out type %d' % t, s < 3, '%.2f s to -80 dBFS' % s)
    rng = np.random.default_rng(1); worst = 0; tiny = False; tops = [114, 100, 33, 200, 100, 115, 100, 100, 11]
    for _ in range(12):
        x = rng.uniform(-1, 1, (3*SR, 2)); x[2*SR:] = 0; moves = [(i*.05, k, int(rng.integers(0, tops[KN[k]]+1))) for i in range(40) for k in [list(KN)[int(rng.integers(0, 9))]]]
        y = run(host, x, moves=moves, bpm=int(rng.integers(40, 250)), **{k: int(rng.integers(0, tops[i]+1)) for k, i in KN.items() if i < 9}); worst = max(worst, np.abs(y).max() if np.isfinite(y).all() else np.inf); tiny |= bool(((np.abs(y) > 0) & (np.abs(y) < 1.2e-38)).any())
    say('full-scale noise, random knobs', worst < 1.3 and not tiny, 'peak %.2f, denormals %s' % (worst, tiny))
    x = loop()
    for n, k in LOOPS.items(): a, b = (db(rms(run(h, x, **{**DEFAULT, **k}))) for h in (host, REF)); say('loop ' + n, abs(a-b) < 1, '%.1f dBFS RMS (reference %.1f)' % (a, b))
    say('memory', not UNCLEAN, 'no denormal, NaN or value above 16 in state or delay memory in any run above ' + str(UNCLEAN[:2]))
    print('%d failed' % len(set(bad))); return 1 if bad else 0
if __name__ == '__main__':
    subprocess.run(['cc', '-O3', '-ffast-math', '-o', REF, HERE/'ref.c', '-lm'], check=True)
    subprocess.run(['cc', '-O2', '-DZFX_HAS_NOTE_GLYPHS=0', '-DZFX_HAS_FOOTSWITCH_MODES=0', '-DZFX_HOST', '-w', '-I', sys.argv[1], '-o', HOST, HERE/'host.c', '-lm'], check=True)
    sys.exit(check(HOST))
