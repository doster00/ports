"""contact sheet: sheet.py <dir> <out.png> <glob>..."""
import sys, glob, os
from PIL import Image, ImageDraw
d, out, pats = sys.argv[1], sys.argv[2], sys.argv[3:]
fs = [f for p in pats for f in sorted(glob.glob(os.path.join(d, p)))]
cw, ch, n = 400, 300, 4; rows = (len(fs) + n - 1) // n
s = Image.new('RGB', (cw * n, (ch + 14) * rows), (90, 0, 90)); dr = ImageDraw.Draw(s)
for i, f in enumerate(fs):
    im = Image.open(f).convert('RGB'); sz = im.size; im.thumbnail((cw, ch)); x, y = i % n * cw, i // n * (ch + 14)
    s.paste(im, (x, y + 14)); dr.text((x + 2, y + 1), os.path.basename(f) + ' %dx%d' % sz, fill=(255, 255, 255))
s.save(out)
