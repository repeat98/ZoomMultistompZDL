#!/usr/bin/env python3
"""Lays the reverb's lines out in the shared ring and writes gloaming_tables.h (--check: compare only).
Lengths are half-rate samples (22.05 kHz) and prime. A tap is (line, delay, gain); gains are scaled to the mode's level."""
import sys, json, pathlib
MASK = 32767
# in: four all-passes a side (length, gain);
# A, B: a half's all-pass, line, all-pass, line (s d m e); ks, km: their gains; depth: sway at MOD 100, samples; trim: decay calibration
MODES = json.loads((pathlib.Path(__file__).parent/'modes.json').read_text())
def layout(m):
    """write head of every line, as an offset from the common write position: each line's oldest sample ends before the next line starts"""
    at, base = 0, {}
    lines = [('L%d' % i, n) for i, n in enumerate(m['inL'])] + [('R%d' % i, n) for i, n in enumerate(m['inR'])]
    lines += [(h + k, n) for h in 'AB' for k, n in zip('sdme', m[h])]
    for name, n in lines:
        at += n + 8 + (int(m['depth']) + 2 if name[1] in 'de' and name[0] in 'AB' else 0); base[name] = at
    assert at <= MASK + 1, at
    return base, dict(lines)
def row(m):
    b, n = layout(m); f = lambda v: ('%.7g' % v if any(c in '%.7g' % v for c in '.e') else '%.7g.0' % v) + 'f'; T = (sum(m['A']) + sum(m['B'])) / 2 / 22050
    ap = lambda k: '{ %d, %d }' % (b[k], b[k] - n[k])
    tap = lambda t: '{ %d, %d }' % (b[t[0]] - t[1], round(16384 * t[2] * m['level']))   # in 1/2048; the ring runs at an eighth of the input
    for t in m['L'] + m['R']: assert 4 <= t[1] <= n[t[0]], t
    out = ['{ ' + ', '.join(ap('%s%d' % (s, i)) for i in range(4) for s in 'LR') + ' }', '{ ' + ', '.join(map(f, m['kin'])) + ' }']
    out.append('{ ' + ',\n        '.join('{ %s }' % ', '.join(ap(h + k) for k in 'sdme') for h in 'AB') + ' }')
    pad = lambda t: t + [[t[0][0], t[0][1], 0]] * (TAPS - len(t))
    out += ['{ %s, %s }, %s' % (f(m['ks']), f(m['km']), f(m['depth'])), '%s, %s, %s' % (f(T * m['trim']), f(m['damp']), f(m['air'])), '{ ' + ',\n        '.join('{ %s }' % ', '.join(map(tap, pad(m[s]))) for s in 'LR') + ' }']
    return '    { ' + ',\n      '.join(out) + ' },\n'
def halfband(n, width):
    """two all-pass chains whose half sum is an elliptic half-band low-pass; width: transition over the sample rate"""
    from math import tan, sin, cos, pi, sqrt
    k = tan((1 - width*2)*pi/4)**2; r = sqrt(sqrt(1 - k*k)); e = .5*(1 - r)/(1 + r); q = e + 2*e**5 + 15*e**9 + 150*e**13; out = []
    for i in range(1, n + 1):
        w = (q**.25*sum((-1)**j*q**(j*(j+1))*sin((2*j+1)*i*pi/(2*n+1)) for j in range(8))/(.5 + sum((-1)**j*q**(j*j)*cos(2*j*i*pi/(2*n+1)) for j in range(1, 8))))**2
        x = sqrt((1 - w*k)*(1 - w/k))/(1 + w); out.append((1 - x)/(1 + x))
    return out
TAPS = 10
def text():
    h = '/* Written by tables.py. */\n'
    h += 'static const float half_band[5][2] = { %s };\n' % ', '.join('{ %.8ff, %.8ff }' % (c, 1 - c*c) for c in halfband(5, (11750 - 10300)/44100))
    return h + 'static const struct mode modes[] = {\n' + ''.join(row(m) for m in MODES) + '};\n'
if __name__ == '__main__':
    p = pathlib.Path(__file__).parent/'gloaming_tables.h'
    if '--check' in sys.argv: assert p.read_text() == text(), 'run tables.py'
    else: p.write_text(text())
