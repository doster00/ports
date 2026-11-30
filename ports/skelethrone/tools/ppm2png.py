# Converte PPM (P6) em PNG sem dependências; reduz pela metade com --half. Uso: python ppm2png.py in.ppm out.png [--half]
import struct, sys, zlib
src, dst = sys.argv[1:3]
d = open(src, 'rb').read()
parts = d.split(b'\n', 3)
w, h = map(int, parts[1].split()); px = parts[3]
step = 2 if '--half' in sys.argv else 1
rows = []
for y in range(0, h, step):
    line = px[y * w * 3:(y + 1) * w * 3]
    if step == 2:
        line = b''.join(line[x * 3:x * 3 + 3] for x in range(0, w, 2))
    rows.append(b'\x00' + line)
W, H = (w + step - 1) // step, (h + step - 1) // step
def chunk(t, b): return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)
open(dst, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(b''.join(rows), 6)) + chunk(b'IEND', b''))
print(dst, W, H)
