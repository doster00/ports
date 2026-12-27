#!/usr/bin/env python3
"""ppm2png.py IN.ppm OUT.png (P6 8 bits, sem dependências)"""
import sys, zlib, struct
def read_ppm(p):
    d = open(p, 'rb').read()
    parts = []; i = 0
    while len(parts) < 4:
        while d[i:i+1].isspace(): i += 1
        if d[i:i+1] == b'#':
            while d[i:i+1] != b'\n': i += 1
            continue
        j = i
        while not d[j:j+1].isspace(): j += 1
        parts.append(d[i:j]); i = j
    i += 1
    assert parts[0] == b'P6'
    w, h = int(parts[1]), int(parts[2])
    return w, h, d[i:i+w*h*3]
def write_png(p, w, h, rgb):
    raw = b''.join(b'\0' + rgb[y*w*3:(y+1)*w*3] for y in range(h))
    def chunk(t, b): return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))
w, h, rgb = read_ppm(sys.argv[1]); write_png(sys.argv[2], w, h, rgb); print(sys.argv[2], w, h)
