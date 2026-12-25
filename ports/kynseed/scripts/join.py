import sys, os
from PIL import Image
f = [x for x in sys.argv[2:] if os.path.exists(x)]; ims = [Image.open(x).convert('RGB') for x in f]
w, h = ims[0].size; c = min(2, len(ims)); s = Image.new('RGB', (w * c, h * ((len(ims) + c - 1) // c)))
for i, m in enumerate(ims): s.paste(m, (i % c * w, i // c * h))
s.save(sys.argv[1]); print(len(ims), 'images')
