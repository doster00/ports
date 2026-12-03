#!/usr/bin/env python3
"""Folha de contato (meia escala, 4 colunas) das capturas rgb24 1024x768 de uma pasta. Uso: sheet.py <pasta>"""
import glob, os, struct, sys, zlib
d = sys.argv[1]
files = sorted(glob.glob(os.path.join(d, 'shot-*.rgb')), key=lambda f: int(os.path.basename(f)[5:-4]))
W, H, s, cols = 1024, 768, 2, 4
cw, ch = W // s, H // s
rows = (len(files) + cols - 1) // cols
w, h = cw * cols, ch * rows
out = bytearray(w * h * 3)
for i, f in enumerate(files):
    raw = open(f, 'rb').read()
    ox, oy = (i % cols) * cw, (i // cols) * ch
    for y in range(ch):
        src = memoryview(raw)[(y * s) * W * 3:(y * s + 1) * W * 3]
        row = bytearray(cw * 3)
        row[0::3] = src[0::6]; row[1::3] = src[1::6]; row[2::3] = src[2::6]
        o = ((oy + y) * w + ox) * 3
        out[o:o + cw * 3] = row
data = b''.join(b'\0' + bytes(out[y * w * 3:(y + 1) * w * 3]) for y in range(h))
c = lambda t, x: struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x) & 0xffffffff)
open(os.path.join(d, 'sheet.png'), 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(data, 6)) + c(b'IEND', b''))
print([os.path.basename(f) for f in files])
