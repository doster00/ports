#!/usr/bin/env python3
"""Converte dump de quadro do carregador T2 (nvn-frame-ppm-*.bin.gz = PPM P6 gzipado) em PNG, sem PIL.
Uso: python -I ppm2png.py <entrada.bin.gz|.ppm> <saída.png>"""
import gzip, struct, sys, zlib

src, dst = sys.argv[1], sys.argv[2]
d = (gzip.open if src.endswith('.gz') else open)(src, 'rb').read()
parts = d.split(b'\n', 3)
assert parts[0] == b'P6', 'não é PPM P6'
w, h = map(int, parts[1].split()); body = parts[3][:w * h * 3]
raw = b''.join(b'\0' + body[y * w * 3:(y + 1) * w * 3] for y in range(h))
chunk = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)
open(dst, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                      chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))
print(dst, w, 'x', h)
