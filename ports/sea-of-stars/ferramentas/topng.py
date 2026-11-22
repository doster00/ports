import sys, zlib, struct
src, dst, w, h = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
raw = open(src, 'rb').read()
step = 2  # reduz pela metade para ver rapido
rows = []
for y in range(0, h, step):
    row = raw[y*w*4:(y+1)*w*4]
    px = b''.join(row[x*4:x*4+3] for x in range(0, w, step))
    rows.append(b'\x00' + px)
data = zlib.compress(b''.join(rows), 6)
def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w//step, h//step, 8, 2, 0, 0, 0)) + chunk(b'IDAT', data) + chunk(b'IEND', b'')
open(dst, 'wb').write(png)
