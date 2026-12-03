# Converte captura crua RGBA (kmsgrab) em PNG, só com zlib. Uso: rgba2png.py <arq.rgba> <largura> <altura> [saida.png]
import sys, zlib, struct
src, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); dst = sys.argv[4] if len(sys.argv) > 4 else src.rsplit('.', 1)[0] + '.png'
raw = open(src, 'rb').read(); assert len(raw) >= w * h * 4, f'{len(raw)} bytes, esperado {w*h*4}'
rows = b''.join(b'\0' + raw[y * w * 4:(y + 1) * w * 4] for y in range(h))
def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 6)) + chunk(b'IEND', b'')
open(dst, 'wb').write(png); print(dst)
