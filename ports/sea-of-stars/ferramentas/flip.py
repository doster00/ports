"""Captura .rgba da ponte (de baixo para cima) -> PNG na orientacao certa, reduzido pela metade.
uso: python flip.py tela.rgba saida.png [w h]   (padrao 1280 720)"""
import sys, zlib, struct
src, dst = sys.argv[1], sys.argv[2]
w, h = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) > 4 else (1280, 720)
raw = open(src, 'rb').read(); step = 2; rows = []
for y in range(h - 1, -1, -step):
    row = raw[y*w*4:(y+1)*w*4]
    rows.append(b'\x00' + b''.join(row[x*4:x*4+3] for x in range(0, w, step)))
def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(dst, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w//step, h//step, 8, 2, 0, 0, 0))
                      + chunk(b'IDAT', zlib.compress(b''.join(rows), 6)) + chunk(b'IEND', b''))
