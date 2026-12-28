#!/usr/bin/env python3
"""Draws the 128x64 screen picture as PBM: picture.py NAME OUT.pbm. Original pixel art: a resonant low-pass curve with its sweep, three dials."""
import sys, math
F = {'A':'0E1111','R':'1E11111E141211','U':'1111111111110E','W':'11111115151B11','P':'1E11111E101010','Q':'0E11111115120D','Y':'11110A04040404','S':'0F10100E01011E','T':'1F040404040404','E':'1F10101E10101F','C':'0E11101010110E','H':'1111111F111111','O':'0E11111111110E',
     'L':'1010101010101F','M':'111B1515111111','I':'0E04040404040E','X':'11110A040A1111','F':'1F10101E101010','B':'1E11111E11111E','.':'00000000000C0C',' ':'00000000000000'}
P = [[0] * 128 for _ in range(64)]
def px(x, y, v=1):
    if 0 <= x < 128 and 0 <= y < 64: P[y][x] = v
def box(x0, y0, x1, y1, v=1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): px(x, y, v)
def text(s, x, y, v=1, sx=1, sy=1):
    for c in s:
        for r in range(7):
            b = int(F[c][2*r:2*r+2], 16)
            for i in range(5):
                if b >> (4 - i) & 1: box(x + i*sx, y + r*sy, x + i*sx + sx - 1, y + r*sy + sy - 1, v)
        x += 6 * sx
name = sys.argv[1].upper()
box(0, 0, 127, 25)                                       # name plate, white on black
text(name, 3, 6, 0, 1, 2)
def curve(shift):                                        # a resonant low-pass, drawn as a joined line
    last = None
    for x in range(58, 126):
        f = 2 ** ((x - shift) / 9.5); h = 1 / math.sqrt((1 - f*f) ** 2 + (f / 3) ** 2)
        y = max(2, min(24, round(15 - 9.5 * math.log10(h) * 2)))
        yield x, y, y if last is None else last
        last = y
for x, y, was in curve(100):
    for i in range(min(y, was), min(23, max(y, was)) + 1): px(x, i, 0)
for shift in (88, 112):                                  # where the sweep takes it
    for x, y, was in curve(shift):
        for i in range(min(y, was), min(23, max(y, was)) + 1):
            if (x + i) % 3 == 0: px(x, i, 0)
for y in range(28, 64):                                  # brushed panel
    for x in range(128): px(x, y, int((x + y) % 4 == 0 and y % 2 == 0))
for x, label in ((21, 'FREQ'), (64, 'RESO'), (107, 'TYPE')):
    w = 6 * len(label) + 1; box(x - 15, 29, x + 14, 52, 0); box(x - w//2 - 1, 54, x + w//2, 63, 0); text(label, x - w//2 + 1, 56)
with open(sys.argv[2], 'w') as f: f.write('P1\n128 64\n' + '\n'.join(' '.join(map(str, r)) for r in P) + '\n')
