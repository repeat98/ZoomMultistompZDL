#!/usr/bin/env python3
"""Draws the 128x64 screen picture as PBM: picture.py OUT.pbm. Original pixel art: the name, the comb of a flanger, three dials."""
import sys, math
F = {'L':'1010101010101F','N':'11191915131311','G':'0E11101711110E','-':'0000001F000000','T':'1F040404040404','A':'0E11111F111111','M':'111B1515111111','2':'0E11010204081F','1':'040C040404040E','R':'1E11111E141211','E':'1F10101E10101F',
     'D':'1E11111111111E','P':'1E11111E101010','H':'1111111F111111','F':'1F10101E101010','B':'1E11111E11111E','.':'00000000000C0C'}
P = [[0] * 128 for _ in range(64)]
def box(x0, y0, x1, y1, v=1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): P[y][x] = v
def text(s, x, y, v=1, sx=1, sy=1):
    for c in s:
        for r in range(7):
            b = int(F[c][2*r:2*r+2], 16)
            for i in range(5):
                if b >> (4 - i) & 1: box(x + i*sx, y + r*sy, x + i*sx + sx - 1, y + r*sy + sy - 1, v)
        x += 6 * sx
box(0, 0, 127, 25)                                       # name plate, white on black
text('FLNGR-21', 3, 6, 0, 1, 2)
for x in range(54, 124):                                 # evenly spaced notches on a logarithmic axis
    h = abs(math.sin(math.pi * .6 * 2 ** ((x - 54) / 21)))
    box(x, 22 - round(18 * h), x, 23, 0)
for x, label in ((21, 'RATE'), (64, 'DEPTH'), (107, 'F.B')):
    text(label, x - 3 * len(label) + 1, 56)
with open(sys.argv[1], 'w') as f: f.write('P1\n128 64\n' + '\n'.join(' '.join(map(str, r)) for r in P) + '\n')
