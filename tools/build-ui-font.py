#!/usr/bin/env python3
"""Rasterize two open storybook faces into a native RLE atlas.

Development-only tool. The game decodes the generated Lisp data, no Pillow,
system font file, FreeType or image loader required at runtime.
"""
from pathlib import Path
from itertools import groupby
from PIL import Image, ImageDraw, ImageFont
ROOT=Path(__file__).resolve().parents[1]
FONT=Path('/usr/share/fonts/truetype/artifacts')
cell=64
extras='ÁÀÂÃÉÊÍÓÔÕÚÜÇáàâãéêíóôõúüçºª°’“”'
im=Image.new('L',(16*cell,16*cell))
for bank,filename in enumerate(['nunito/Nunito_700Bold.ttf','caveat/Caveat_700Bold.ttf']):
    font=ImageFont.truetype(str(FONT/filename),72)
    for i,char in enumerate(''.join(map(chr,range(32,127)))+extras):
        extended=i>=95
        font=ImageFont.truetype(str(FONT/filename),62 if extended else 72)
        glyph=Image.new('L',(128,64))
        # baseline at 50, ascenders and descenders fit inside the cell.
        box=font.getbbox(char,anchor='ls')
        if box[2]<=box[0]: continue
        baseline=min(63-box[3],max(49,2-box[1])) if extended else 49
        ImageDraw.Draw(glyph).text((3-box[0],baseline),char,font=font,fill=255,anchor='ls')
        width=47 if bank==0 else 51
        crop=glyph.crop((0,0,max(1,box[2]-box[0]+6),64))
        if crop.width>width: crop=crop.resize((width,64),Image.Resampling.LANCZOS)
        slot=i-95 if extended else i
        x=(slot%16)*cell+(cell-crop.width)//2
        y=((12+bank*2 if extended else bank*6)+slot//16)*cell
        im.paste(crop,(x,y))
ImageDraw.Draw(im).rectangle((15*cell,5*cell,16*cell-1,6*cell-1),fill=255)
data=[]
for v,g in groupby(im.tobytes()):
    n=sum(1 for _ in g)
    data.extend((n,v))
print(len(data)//2,'runs')
s=';;;; Generated Nunito and Caveat glyph coverage; see docs/FONT-LICENSE-*.txt.\n(in-package :leaf-gl)\n(defparameter *storybook-font-rle*\n  #(\n'
for i in range(0,len(data),28):
    s+='    '+' '.join(map(str,data[i:i+28]))+'\n'
s+='  ))\n'
(ROOT/'leaf-gl/font-data.lisp').write_text(s)
