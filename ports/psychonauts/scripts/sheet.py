#!/usr/bin/env python3
"""sheet.py PASTA SAIDA.png [colunas] [quadros...]: folha com as capturas frame-NNNNNN.ppm, numeradas (25/12/2026)."""
import sys, glob
from PIL import Image, ImageDraw
d, out = sys.argv[1:3]; c = int(sys.argv[3]) if len(sys.argv) > 3 else 4; want = [int(x) for x in sys.argv[4:]]
fs = [f for f in sorted(glob.glob(d + '/frame-*.ppm')) if not want or int(f[-10:-4]) in want]
ims = [Image.open(f).convert('RGB') for f in fs]; w, h = ims[0].size
S = Image.new('RGB', (w * c, h * ((len(ims) + c - 1) // c)))
for k, (f, i) in enumerate(zip(fs, ims)):
    ImageDraw.Draw(i).text((5, 5), f[-10:-4], fill=(255, 255, 0)); S.paste(i, ((k % c) * w, (k // c) * h))
S.save(out); print(len(ims))
