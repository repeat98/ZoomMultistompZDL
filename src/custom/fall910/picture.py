"""Generate Fall910's one-bit screen. Feed the PBM to ziddle effect icon."""
import sys

font = dict(D='1e11111111111e', U='1111111111110e', S='0f10100e01011e',
            K='11121418141211', P='1e11111e101010', A='0e11111f111111',
            T='1f040404040404', F='1f10101c101010', B='1e11111e11111e',
            R='1e11111e141211', N='11191915131111')
font.update(L='1010101010101f', I='0e04040404040e', O='0e11111111110e')
font.update({'9': '0e11110f01020c', '1': '040c040404040e', '0': '0e11131519110e'})
data = [[int(y < 26) for _ in range(128)] for y in range(64)]


def label(text, x, y, size, ink):
    for char in text:
        for i, row in enumerate(bytes.fromhex(font[char])):
            for j in range(5):
                if row & (16 >> j):
                    a = x+j*size
                    for k in range(size):
                        data[y+i*size+k][a:a+size] = [ink]*size
        x += 6*size


label('FALL910', 5, 6, 2, 0)
for i in range(5):
    for y in range(4+3*i, 7+3*i):
        data[y][93+6*i:98+6*i] = [0]*5
for x, word in [(21, 'RATIO'), (64, 'FDBK'), (107, 'RTN')]:
    label(word, x-3*len(word)+1, 56, 1, 1)
with open(sys.argv[1], 'w') as stream:
    print('P1', 128, 64, file=stream)
    for row in data:
        print(*row, file=stream)
