#!/usr/bin/env python3
"""Converte capturas kmsgrab (rgb24 cru) em PNG. Uso: rgb2png.py <arquivo.rgb>... [--size 1024x768]"""
import struct, sys, zlib
args = [a for a in sys.argv[1:] if not a.startswith("--")]
w, h = 1024, 768
for a in sys.argv[1:]:
    if a.startswith("--size="):
        w, h = map(int, a[7:].split("x"))
for path in args:
    raw = open(path, "rb").read()
    rows = b"".join(b"\0" + raw[y * w * 3:(y + 1) * w * 3] for y in range(h))
    c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    png = b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(rows, 6)) + c(b"IEND", b"")
    open(path[:-4] + ".png", "wb").write(png)
    print(path[:-4] + ".png")
