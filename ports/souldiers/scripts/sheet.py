"""Folha de capturas. uso: sheet.py <pasta> [colunas]"""
from PIL import Image, ImageDraw
import glob, os, re, sys
os.chdir(sys.argv[1]); c = int(sys.argv[2]) if len(sys.argv) > 2 else 4
for f in glob.glob('shot-*.ppm'): Image.open(f).save(f[:-3] + 'png'); os.remove(f)
fs = sorted(glob.glob('shot-*.png'), key=lambda f: int(re.findall(r'\d+', f)[0])); w, h = 426, 240
o = Image.new('RGB', (w * c, h * max(1, (len(fs) + c - 1) // c)))
for i, f in enumerate(fs):
    m = Image.open(f).convert('RGB').resize((w, h)); ImageDraw.Draw(m).text((4, 4), f[5:-4], fill='lime'); o.paste(m, ((i % c) * w, (i // c) * h))
o.save('sheet.png'); print(len(fs), 'capturas')
