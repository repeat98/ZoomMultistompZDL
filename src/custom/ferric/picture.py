#!/usr/bin/env python3
"""Draws the 128x64 screen picture as PBM: picture.py NAME OUT.pbm. Original pixel art: two reels, the tape between them, three dials."""
import sys, math
F = {'A':'0E1111','R':'1E11111E141211','U':'1111111111110E','S':'0F10100E01011E','T':'1F040404040404','E':'1F10101E10101F','C':'0E11101010110E','H':'1111111F111111','O':'0E11111111110E',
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
def reel(cx, cy, r):
    for y in range(-r, r + 1):
        for x in range(-r, r + 1):
            d, a = math.hypot(x, y), math.degrees(math.atan2(y, x)) % 120
            if d <= r + .3: px(cx + x, cy + y, int(d > r - 1.2 or d < 2.2 and d > .9 or r*.35 < d < r*.75 and 30 < a < 90))
name = sys.argv[1].upper()
box(0, 0, 127, 25)                                       # name plate, white on black
text(name, 3, 6, 0, 1, 2)
for cx in (74, 110):
    for y in range(-13, 14):
        for x in range(-13, 14):
            if math.hypot(x, y) <= 12.3: px(cx + x, 12 + y, 0)
    reel(cx, 12, 11)
for x in range(74, 111): px(x, 24, 0)                    # tape
for y in range(28, 64):                                  # brushed panel
    for x in range(128): px(x, y, int((x + y) % 4 == 0 and y % 2 == 0))
for x, label in ((21, 'F.B'), (64, 'MIX'), (107, 'TIME')):
    w = 6 * len(label) + 1; box(x - 15, 29, x + 14, 52, 0); box(x - w//2 - 1, 54, x + w//2, 63, 0); text(label, x - w//2 + 1, 56)
with open(sys.argv[2], 'w') as f: f.write('P1\n128 64\n' + '\n'.join(' '.join(map(str, r)) for r in P) + '\n')
