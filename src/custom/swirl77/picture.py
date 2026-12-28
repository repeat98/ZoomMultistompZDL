"""Original 128 x 64 panel. Pipe its PBM file through ziddle effect icon."""
import math
import sys

font = dict(S="0f10100e01011e", W="1111111515150a", I="0e04040404040e", R="1e11111e141211",
            L="1010101010101f", A="0e11111f111111", T="1f040404040404", E="1f10101e10101f",
            C="0f10101010100f", O="0e11111111110e", V="11111111110a04")
font['7'] = "1f010102040808"
p = [[int(y < 26) for _ in range(128)] for y in range(64)]

def text(word, x, y, scale, ink):
    for ch in word:
        for i, bits in enumerate(bytes.fromhex(font[ch])):
            for j in range(5):
                if bits & (16 >> j):
                    for row in range(scale):
                        p[y+i*scale+row][x+j*scale:x+(j+1)*scale] = [ink]*scale
        x += 6*scale

text("SWIRL77", 5, 6, 2, 0)
for j in range(33):
    for phase in [0, 0.72, 1.44]:
        y = round(12+7.5*math.sin(2*math.pi*j/32+phase))
        p[y][91+j] = p[y+1][91+j] = 0
for x, label in [(21,'RATE'),(64,'COLOR'),(107,'LEVEL')]:
    text(label, x-3*len(label)+1, 56, 1, 1)
with open(sys.argv[1], 'w') as f:
    print("P1",128,64,file=f)
    for row in p:
        print(*row,file=f)
