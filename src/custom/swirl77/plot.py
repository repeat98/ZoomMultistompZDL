"""Static scientific plot of the calibration data from both binaries and the pedal."""
import argparse
import base64
import struct
import zlib
from pathlib import Path
import measure as m
import numpy as np
from xml.sax.saxutils import escape

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("reference", type=Path)
parser.add_argument("work", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
svg=['<svg xmlns="http://www.w3.org/2000/svg" width="1180" height="1540" viewBox="0 0 1180 1540" role="img" aria-labelledby="title desc">',
     '<title id="title">Phaser response across the sweep</title>',
     '<desc id="desc">The higher and lower notches appear as moving dark bands. Each row compares a recorded Small Stone to StonePha and Swirl77 at the same clock setting and color.</desc>',
     '<rect width="1180" height="1540" fill="#faf8f1"/>',
     '<style>text{font-family:Helvetica Neue,Arial,sans-serif; font-variant-numeric:tabular-nums}</style>']
def txt(x,y,s,size=16,color='#21211e',weight=400,anchor='start'):
    svg.append(f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-size="{size}" fill="{color}" font-weight="{weight}">{escape(str(s))}</text>')
def png(matrix):
    # Deep blue in the moving nulls, ivory at unity, burnt orange at resonances.
    knots=[-25,-14,-7,-3,0,4,10]
    rgb=np.array([[12,26,48],[23,68,106],[58,127,148],[151,190,182],[238,233,206],[236,162,72],[177,57,32]])
    colors=np.stack([np.interp(matrix,knots,ch) for ch in rgb.T],axis=-1).round().astype(np.uint8)
    def be(n): return struct.pack('>I',n)
    def chunk(tag,body):
        return be(len(body))+tag+body+be(zlib.crc32(tag+body))
    h,w=matrix.shape
    address=be(w)+be(h)+bytes([8,2,0,0,0])
    rows=b''.join(b'\0'+p.tobytes() for p in colors)
    image=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',address)+chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b'')
    return base64.b64encode(image).decode()
def heat(x,y,w,h,db):
    svg.append(f'<image x="{x}" y="{y}" width="{w}" height="{h}" preserveAspectRatio="none" href="data:image/png;base64,{png(db)}"/>')
def rule(y):svg.append(f'<path d="M40 {y}h1100" stroke="#cbcbbf"/>')
txt(40,48,'Swirl77   /   MS-70CDR  0.10',16,'#46685b',600)
txt(40,99,'Where the two notches travel',39,weight=600)
txt(40,136,'Dark bands show the frequencies that drop out as the phaser sweeps. Orange shows resonance.',19)
heat(806,71,333,14,np.tile(np.linspace(-25,10,250),(5,1)))
for value in [-25,-15,-5,0,10]:
    txt(806+333*(value+25)/35,62,f'{value:+d}' if value else '0 dB',14,anchor='middle')
rule(161)
left=[213,531,849]
for j,name in enumerate(['Small Stone','StonePha','Swirl77']):
    txt(left[j],198,name,24,weight=600)
    txt(left[j],219,['Recorded pedal','Stock ZDL   /   1.00','Prototype ZDL   /   0.10'][j],15,'#55645e')
for i,(clock,rate,stock,sec) in enumerate(m.CASES):
    x=m.read(args.reference/'input_dry.wav',sec)
    dry=m.blocks(x)
    for c in [0,1]:
        y=248+(i*2+c)*183
        files=[args.reference/f'colour={c}_rate={clock}oclock.wav',args.work/f'StonePha-{c}-{stock[c]}.wav',args.work/f'Swirl77-{c}-{rate}.wav']
        txt(40,y+55,['9 o’clock','Noon','3 o’clock'][i],19,weight=600)
        txt(40,y+80,['Down','Up'][c],17,'#485c54')
        for d,tag in [(0,'10 kHz'),(.5,'1 kHz'),(1,'100 Hz')]:
            txt(200,y+5+128*d,tag,14,'#555d58',anchor='end')
        for j,path in enumerate(files):
            stats,db=m.analyze(m.read(path,sec),dry)
            if j==0:ref=db
            diff=ref-db
            adjusted=db+np.median(diff)
            heat(left[j],y,290,128,adjusted.T[::-1])
            hz=stats[0]
            text=f'{hz:.3f} Hz'
            txt(left[j],y+150,text,15)
            flag=f'{stats[1]} cycle'+('s' if stats[1]!=1 else '') if j==0 else f'{np.mean(abs(adjusted-ref)):.2f} dB error'
            txt(left[j]+290,y+150,flag,15,'#495955',anchor='end')
        if c:rule(y+167)
txt(40,1372,'Each tile covers one cycle from low to high and back. The vertical scale is logarithmic from 100 Hz to 10 kHz.',17)
txt(40,1403,'The error is the average absolute difference from the pedal across frequency and sweep position after matching level.',17)
txt(40,1434,'The reference also guided tuning. Slow COLOR UP has one complete cycle. The recorded pedal’s board revision is unknown.',17)
rule(1464)
txt(40,1500,'Carson et al.  /  DAFx23 Small Stone calibration recordings',15,'#46685b',500)
txt(1140,1500,'Ziddle 1796941187   ·   MS-70CDR 2.10',15,'#46685b',500,'end')
svg.append('</svg>')
result=args.output
result.write_text('\n'.join(svg))
import xml.etree.ElementTree as ET
root=ET.parse(result)
assert len(root.findall('.//{http://www.w3.org/2000/svg}image'))==19
print(result,len(result.read_bytes()))
