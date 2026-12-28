#!/usr/bin/env python3
"""Draws the 128x64 screen picture as PBM: picture.py NAME OUT.pbm. Original pixel art: a low sun, its rings fading over water, three dials."""
import sys, math
F = {'G':'0E11101711110E','L':'1010101010101F','N':'11191915131311','A':'0E11111F111111','B':'1E11111E11111E','C':'0E11101010110E','D':'1E11111111111E','E':'1F10101E10101F','I':'0E04040404040E','K':'11121418141211','M':'111B1515111111','O':'0E11111111110E',
     'R':'1E11111E141211','S':'0F10100E01011E','U':'1111111111110E','V':'11111111110A04','X':'11110A040A1111','Y':'11110A04040404'}
P = [[0] * 128 for _ in range(64)]
def px(x, y, v=1):
    if 0 <= x < 128 and 0 <= y < 64: P[y][x] = v
def box(x0, y0, x1, y1, v=1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): px(x, y, v)
def text(s, x, y, v=1, sy=1):
    for c in s:
        for r in range(7):
            b = int(F[c][2*r:2*r+2], 16)
            for i in range(5):
                if b >> (4 - i) & 1: box(x + i, y + r*sy, x + i, y + r*sy + sy - 1, v)
        x += 6
name = sys.argv[1].upper()
box(0, 0, 127, 25)                                       # name plate, white on black
text(name, 3, 6, 0, 2)
for y in range(1, 19):                                   # sun and rings above the horizon
    for x in range(56, 126):
        d = math.hypot(x - 91, y - 18); a = math.degrees(math.atan2(18 - y, x - 91))
        ring = any(abs(d - r) < .5 and (k == 0 or a % (3.2*k) < 3.2) for k, r in enumerate((13, 17, 22, 28, 34)))
        if d < 9.6 or ring: px(x, y, 0)
for y, half, gap in ((20, 30, 0), (22, 20, 5), (24, 10, 3)):   # water
    for x in range(91 - half, 92 + half):
        if not gap or (x - 91) % gap: px(x, y, 0)
for y in range(28, 64):                                  # brushed panel
    for x in range(128): px(x, y, int((x + y) % 4 == 0 and y % 2 == 0))
for x, label in ((21, 'DECAY'), (64, 'MIX'), (107, 'MODE')):
    w = 6 * len(label) + 1; box(x - 15, 29, x + 14, 52, 0); box(x - w//2 - 1, 54, x + w//2, 63, 0); text(label, x - w//2 + 1, 56)
with open(sys.argv[2], 'w') as f: f.write('P1\n128 64\n' + '\n'.join(' '.join(map(str, r)) for r in P) + '\n')
