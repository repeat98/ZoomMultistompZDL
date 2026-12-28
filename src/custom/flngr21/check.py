#!/usr/bin/env python3
"""Checks flngr21.c on this computer: check.py ZFX_INCLUDE_DIR (needs numpy and scipy)."""
import os, subprocess, sys, tempfile, pathlib
import numpy as np
from scipy.signal import csd, welch, hilbert
HERE = pathlib.Path(__file__).parent; SR = 44100; BAD = []
tmp = pathlib.Path(tempfile.mkdtemp())
def build(name, source, *flags): subprocess.run(['cc', '-O2', '-w', *flags, '-DZFX_HOST', '-DZFX_HAS_NOTE_GLYPHS=0', '-DZFX_HAS_FOOTSWITCH_MODES=0', '-I', sys.argv[1], '-o', tmp/name, source, '-lm'], check=True)
build('host', HERE/'host.c'); build('strict', HERE/'host.c', '-fsanitize=address,undefined,float-cast-overflow', '-fno-sanitize-recover=all')
code = (HERE/'flngr21.c').read_text(); both = code.replace('if (k && twins)', 'if (0)'); assert both != code       # the same effect, always running both lines
(tmp/'flngr21.c').write_text(both); (tmp/'both.c').write_text((HERE/'host.c').read_text()); build('both', tmp/'both.c', '-I', str(HERE))
KNOBS = dict(RATE=30, DEPTH=70, FB=35, MIX=50, MANU=0, MODE=0, SYNC=0, DELAY=0); NAMES = list(KNOBS) + ['BPM', 'ON']
TOPS = dict(RATE=100, DEPTH=100, FB=100, MIX=100, MANU=100, MODE=4, SYNC=15, DELAY=3)
def run(x, *events, bpm=120, frames=8, host='host', **k):
    """events are (seconds, name, position). The host fails on any denormal, NaN or value left over from an earlier effect."""
    x = np.asarray(x, np.float32); x = x if x.ndim == 2 else np.stack([x, x], 1); x = x[:len(x)//16*16]; x.tofile(tmp/'i')
    p = subprocess.run([tmp/host, tmp/'i', tmp/'o', str(bpm), *(str(v) for v in {**KNOBS, **k}.values()), *('%f:%d=%d' % (t, NAMES.index(n), v) for t, n, v in events)], check=True, env={**os.environ, 'FRAMES': str(frames)}, stdout=subprocess.PIPE)
    run.copied, run.steps, run.cut = map(float, p.stdout.split())
    return np.fromfile(tmp/'o', np.float32).reshape(-1, 2).astype(float)
def ok(name, value, low, high):
    good = low <= value <= high; BAD.extend([] if good else [name]); print('%-4s %-66s %10.3f   limit %g..%g' % ('ok' if good else 'FAIL', name, value, low, high))
def tone(hz, seconds, level=.1): return level*np.sin(2*np.pi*hz*np.arange(int(seconds*SR))/SR)
def noise(seconds, level, seed=1): return np.random.default_rng(seed).standard_normal(int(seconds*SR))*10**(level/20)
def rms(v): return 20*np.log10(np.sqrt(np.mean(np.square(v)))+1e-12)
def pitch(y, hz=1000):
    """Frequency over time of a swept tone, in cents."""
    p = np.unwrap(np.angle(hilbert(y))) - 2*np.pi*hz*np.arange(len(y))/SR
    p = np.convolve(p, np.hanning(133)/np.hanning(133).sum(), 'same'); return 1200*np.log2(np.maximum(1 + np.gradient(p)*SR/(2*np.pi*hz), .01))

n = noise(5, -26); still = dict(DEPTH=0, FB=0, MIX=100)
def transfer(size=16384, **k):
    y = run(n, **{**still, **k})[SR:, 0]; f, a = csd(n[SR:SR+len(y)], y, SR, nperseg=size); return f, a/welch(n[SR:SR+len(y)], SR, nperseg=size)[1]
f, H = transfer(MANU=20); band = lambda q: 10*np.log10(np.mean(abs(H[(f > q*.94) & (f < q*1.06)])**2)); low = 20*np.log10(60/np.hypot(60, 55.6))
for q, want, lo, hi in ((60, low, -.7, .7), (100, -1.1, -.5, .5), (3000, -.3, -.5, .5), (6000, -1.3, -.6, .6), (8000, -2.6, -.8, .8), (10000, -4.5, -1, 1.2), (12000, -7.2, -1.5, 2)):
    ok('wet at %d Hz re 1 kHz against the model\'s %.1f, dB' % (q, want), band(q)-band(1000)-want, lo, hi)
for manu, delay, want in ((0, 0, 2.83), (20, 0, 5.47), (50, 0, 15.36), (0, 1, .77), (50, 1, 3.91)):
    g, h = transfer(65536, MANU=manu, DELAY=delay); w = (g > 300) & (g < 4000); ok('delay at MANU %d %s over the model\'s %.2f ms' % (manu, ('LONG', 'SHRT')[delay], want), -np.polyfit(2*np.pi*g[w], np.unwrap(np.angle(h[w])), 1)[0]*1e3/want, .97, 1.03)
for rate, low_, high in ((74, -824, 816), (30, -131, 131)):                 # 3.02 and 0.40 Hz; the model, measured by pitch() too
    c = pitch(run(tone(1000, 7), **{**still, 'DEPTH': 70, 'RATE': rate})[:, 0])[SR:-SR]; ok('RATE %d, deepest pitch over the model\'s %d cents' % (rate, low_), c.min()/low_, .95, 1.05); ok('  highest over the model\'s %d' % high, c.max()/high, .95, 1.05)
beats = [.25, 1/3, .375, .5, 2/3, .75, 1, 1.5, 2, 3, 4, 5, 6, 7, 8]; worst = 0
def period(y, guess):
    """Seconds between equal sweeps: the best match of the delay curve with itself, near the wanted time."""
    c = pitch(y)[2000:-2000]; c = c - c.mean(); m = max(1, int(8*guess)//1) if guess > 1 else 8; k = int(round(m*guess*SR)); r = max(8, int(k*.012)); e = [np.dot(c[:-(k+r)], c[j:j-(k+r) or None][:len(c)-(k+r)]) for j in range(k-r, k+r+1, max(1, r//200))]
    return (k-r+int(np.argmax(e))*max(1, r//200))/SR/m
for bpm in (60, 120, 180):
    for note in ((1, 2, 6, 7, 10, 15) if bpm == 120 else (4, 7, 11)):
        want = beats[note-1]*60/bpm; m = max(1, int(8*want)) if want > 1 else 8; y = run(tone(1000, (1.6*m*want if m > 1 else 2.2*want)+1.5), bpm=bpm, SYNC=note, **{**still, 'DEPTH': 40})[SR//2:, 0] if want < 1 else None
        if y is None:
            y = run(tone(1000, 2.4*want+1), bpm=bpm, SYNC=note, **{**still, 'DEPTH': 40})[SR//2:, 0]; c = pitch(y)[2000:-2000]; k = int(want*SR); r = int(k*.012); s = max(1, r//100)
            got = max((np.corrcoef(c[:-(k+r)], c[j:j+len(c)-(k+r)])[0, 1], j) for j in range(k-r, k+r+1, s))[1]/SR
        else: got = period(y, want)
        worst = max(worst, abs(got/want-1)); print('     SYNC %2d at %d BPM: %.4f s, wanted %.4f' % (note, bpm, got, want))
ok('SYNC, worst error in percent', worst*100, 0, .5)

x = noise(2, -20); hit = x.copy(); hit[SR//2] = np.nan; y = run(hit, FB=80)
ok('one NaN sample in: samples not finite 50 ms later', np.sum(~np.isfinite(y[SR//2+2205:])), 0, 0)

x = tone(200, 3, .5); step = lambda y: abs(np.diff(y, axis=0)).max()
def jumps(name, events, **k):
    """One jump at 1.5 s: the largest step around it against the largest step of both steady sounds."""
    after = {**KNOBS, **k, **{n: v for _, n, v in events if n in KNOBS}}; steady = max(step(run(x, **{**KNOBS, **k})[SR:]), step(run(x, **after)[SR:]))
    return step(run(x, *events, **k)[SR:])/steady
for name, top in TOPS.items():
    r = max(jumps(name, [(1.5, name, b)], **{**base, name: a}) for a, b in ((0, top), (top, 0)) for base in ({}, dict(MIX=100, FB=70, MANU=30), dict(MODE=2)) if True); ok('%s from end to end in one block, step over the steady one' % name, r, 0, 2)
def moments(a, b, **k):
    """MODE a to b at 20 moments of a sweep: a jump of the clock squeals only at some of them."""
    long = tone(200, 4.2, .5); steady = max(step(run(long, MODE=m, **k)[SR//2:]) for m in (a, b))
    return max(step(run(long, (t, 'MODE', b), MODE=a, **k)[int(t*SR):int(t*SR)+8820])/steady for t in np.arange(1, 3.5, .125))
for k in (dict(MANU=30, MIX=100, FB=70), dict(MANU=60)): ok('MODE at any moment of the sweep, MANU %d, the same' % k['MANU'], max(moments(a, b, **k) for a, b in ((0, 4), (4, 0), (0, 1), (1, 0), (2, 3), (3, 2))), 0, 2)
ok('tempo 120 to 70 with SYNC 1/4, the same', jumps('BPM', [(1.5, 'BPM', 70)], SYNC=7, MIX=100), 0, 2)
off = [(1.5, 'ON', 0), (2, 'ON', 1)]; y = run(x, *off, FB=85); ok('bypass and back, the same', step(y[SR:])/step(run(x, FB=85)[SR:]), 0, 2)
s = slice(int(1.55*SR), int(1.99*SR)); ok('bypassed: difference from the input', abs(y[s, 0]-x.astype(np.float32)[s]).max(), 0, 0)
z = np.zeros(4*SR); z[:SR] = noise(1, -12); y = run(z, (1.0, 'ON', 0), (3.0, 'ON', 1), MIX=100, FB=60); ok('nothing old after a bypass, peak', abs(y[int(3.001*SR):]).max(), 0, 1e-6)

for rate, name in ((0, 'slowest'), (100, 'fastest')):                       # blocks would leave lines 5,512 Hz apart
    y = run(tone(500, 12 if rate == 0 else 4), **{**still, 'RATE': rate, 'DEPTH': 70})[SR:, 0]; f, p = welch(y, SR, 'blackmanharris', nperseg=16384)
    ok('%s sweep of a 500 Hz tone: everything above 5 kHz, dB' % name, 10*np.log10(p[f > 5000].sum()/p.sum()), -300, -70 if rate == 0 else -55)
z = np.zeros(4*SR); z[1000:1040] = .5
for mode in range(5):
    for fb, lo, hi in ((85, -999, -100), (100, -30, 3)): ok('MODE %d, F.B %d, 3.5 s after a click, dBFS' % (mode, fb), rms(run(z, MODE=mode, DEPTH=0, MANU=20, MIX=100, FB=fb)[int(3.5*SR):, 1]), lo, hi)
loud = np.clip(noise(4, -3), -1, 1); ok('full-scale noise, everything at the top: peak', max(abs(run(loud, MODE=m, DELAY=d, FB=100, DEPTH=100, RATE=r, MIX=50)).max() for m in range(5) for d in range(4) for r in (30, 100)), .1, 3)
loud[2*SR:] = 0; y = np.r_[run(loud, FB=100, MIX=100, MANU=50)]; ok('runaway for 2 s after it: peak', abs(y).max(), .1, 3)
for mode in range(5): ok('MODE %d, F.B 92, below runaway, 3.5 s after a click, dBFS' % mode, rms(run(z, MODE=mode, DEPTH=0, MANU=20, MIX=100, FB=92)[int(3.5*SR):, 1]), -999, -100)
ok('F.B 92, level over the input, dB', rms(run(n, FB=92)[SR:])-rms(n), -6, 10)
stereo = np.stack([noise(2, -20), noise(2, -20, 2)], 1).astype(np.float32); y = run(stereo, MIX=0); ok('MIX 0: difference from the input', abs(y-stereo[:len(y)]).max(), 0, 0)
ok('silence in at F.B 100: peak', abs(run(np.zeros(2*SR), FB=100)).max(), 0, 0)
a, b = run(stereo, FB=60), run(stereo, FB=60, frames=16); ok('blocks of 16 against 8, difference in dB', rms(a-b)-rms(a), -999, -30)

worst = 0                                                                   # FL1 computes one line and copies it: the sound must not show it
for k, e in (({}, ()), (dict(MANU=60, DEPTH=100, RATE=100), ()), (dict(DELAY=3, FB=80), ()), (dict(MIX=100, MANU=30), [(.6, 'MODE', 4), (.65, 'MODE', 0), (1.2, 'MODE', 1), (1.3, 'MODE', 2), (1.4, 'MODE', 0), (1.7, 'DELAY', 1)])):
    a, b = run(stereo, *e, **k), run(stereo, *e, host='both', **k); worst = max(worst, abs(a-b).max())
ok('FL1 with one line copied against both computed, difference in dB', 20*np.log10(worst+1e-12), -999, -80)
for mode in range(5): run(stereo, MODE=mode); ok('MODE %d, share of the time one line is copied' % mode, run.copied, *((.9, 1) if mode == 0 else (0, 0)))
y = run(stereo, MIX=100); ok('FL1, wet: difference between left and right', abs(y[:, 0]-y[:, 1]).max(), 0, 1e-5)
y = run(stereo[:, 0], MODE=1, MIX=100)[SR:]; ok('FL2, wet, mono input: correlation of left and right', np.corrcoef(y.T)[0, 1], -.9, .9)
run(stereo, MODE=4, RATE=100, DEPTH=100, MANU=30); ok('fastest, deepest sweep: blocks whose place was not found', run.cut, 0, 0)
y = run(noise(1, -20), MANU=100, DEPTH=0, MIX=100); ok('start at the longest delay: peak before the first sound is due', abs(y[:int(.055*SR)]).max(), 0, 1e-6)
y = run(noise(2, -20), (.9, 'DELAY', 1), (1.4, 'DELAY', 0), MANU=100, DEPTH=0, MODE=4); ok('DELAY at the longest delay: most search steps in a block', run.steps, 0, 50); ok('  blocks of silence that takes', run.cut, 1, 20)
for k in (dict(MANU=100, DEPTH=0), dict(MODE=4, FB=100, DEPTH=100, RATE=100)): run(loud, (1, 'DELAY', 1), (1.2, 'MODE', 3), (1.4, 'ON', 0), (1.5, 'ON', 1), host='strict', **k)      # stops this script at an overflow
print('\n%s' % ('PASS' if not BAD else 'FAILED: ' + '; '.join(BAD))); sys.exit(bool(BAD))
