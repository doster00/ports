# bgra2png.py <arq.bgra> [largura altura] -> PNG ao lado (só zlib). Captura do front DRM (DM_FRONT_SHOT).
import sys, zlib, struct
src = sys.argv[1]; w = int(sys.argv[2]) if len(sys.argv) > 2 else 640; h = int(sys.argv[3]) if len(sys.argv) > 3 else 480
raw = bytearray(open(src, 'rb').read())
raw[0::4], raw[2::4] = raw[2::4], raw[0::4]
raw[3::4] = b'\xff' * (len(raw) // 4)
rows = b''.join(b'\0' + bytes(raw[y * w * 4:(y + 1) * w * 4]) for y in range(h))
def c(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(src.rsplit('.', 1)[0] + '.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + c(b'IDAT', zlib.compress(rows, 6)) + c(b'IEND', b''))
