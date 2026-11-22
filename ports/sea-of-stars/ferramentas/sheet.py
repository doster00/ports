import sys, zlib, struct
# sheet.py saida.png W H arq1.rgba arq2.rgba ... (grade 3 colunas, cada quadro reduzido 1/4)
out, W, H = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); files = sys.argv[4:]
s = 4; tw, th = W // s, H // s; cols = 3; rows_n = (len(files) + cols - 1) // cols
canvas = [bytearray(tw * cols * 3) for _ in range(th * rows_n)]
for k, f in enumerate(files):
    raw = open(f, 'rb').read(); cx, cy = (k % cols) * tw, (k // cols) * th
    for y in range(th):
        row = raw[(y * s) * W * 4:(y * s + 1) * W * 4]
        line = canvas[cy + y]
        for x in range(tw):
            p = (x * s) * 4; line[(cx + x) * 3:(cx + x) * 3 + 3] = row[p:p + 3]
data = zlib.compress(b''.join(b'\x00' + bytes(r) for r in canvas), 6)
def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(out, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', tw * cols, th * rows_n, 8, 2, 0, 0, 0)) + ch(b'IDAT', data) + ch(b'IEND', b''))
