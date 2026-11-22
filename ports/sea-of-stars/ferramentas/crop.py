import sys, zlib, struct
src, dst, W, H, x0, y0, x1, y1, sc = sys.argv[1], sys.argv[2], *map(int, sys.argv[3:10])
raw = open(src, 'rb').read(); rows = []
for y in range(y0, y1):
    line = bytearray()
    for x in range(x0, x1):
        p = (y * W + x) * 4; line += raw[p:p + 3] * sc
    for _ in range(sc): rows.append(b'\x00' + bytes(line))
w, h = (x1 - x0) * sc, (y1 - y0) * sc
def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(dst, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(rows))) + ch(b'IEND', b''))
