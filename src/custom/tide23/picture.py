"""Generate Tide23's 128 x 64 panel. Run ziddle effect icon on the PBM."""
import sys
letters=dict(T='1f040404040404',I='0e04040404040e',D='1e11111111111e',
             E='1f10101e10101f',R='1e11111e141211',A='0e11111f111111',
             N='11191915131311',G='0e11101711110e',L='1010101010101f',Y='11110a04040404')
letters.update({'2':'0e11010204081f','3':'1e01010e01011e'})
img=[[int(y<26) for _ in range(128)] for y in range(64)]
def label(word,x,y,scale,ink):
    for ch in word:
        for i,bits in enumerate(bytes.fromhex(letters[ch])):
            for j in range(5):
                if bits & (16>>j):
                    for row in range(scale):
                        img[y+scale*i+row][x+j*scale:x+j*scale+scale]=[ink]*scale
        x+=6*scale
label('TIDE23',6,6,2,0)
for i,h in enumerate([8,3,7,5,3,5,3,2,3,1]):
    for y in range(12-h,13+h): img[y][83+4*i:85+4*i]=[0,0]
for x,word in [(21,'RANGE'),(64,'DELAY'),(107,'REGEN')]:
    label(word,x-3*len(word)+1,56,1,1)
with open(sys.argv[1],'w') as f:
    print('P1',128,64,file=f)
    for row in img: print(*row,file=f)
