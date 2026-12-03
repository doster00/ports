"""Converte capturas rgb24 (kmsgrab 1024x768 ou glReadPixels 640x480 etc.) em PNG sem depender de PIL.
O tamanho é deduzido pelo número de bytes."""
import glob, os, struct, sys, zlib

SIZES = [(1024, 768), (640, 480), (720, 720), (1280, 720), (720, 1280), (960, 544), (854, 480)]

def png(path, data, W, H):
    raw = b''.join(b'\x00' + data[y * W * 3:(y + 1) * W * 3] for y in range(H))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))

for f in glob.glob(os.path.join(sys.argv[1], 'shot-*.rgb')):
    d = open(f, 'rb').read()
    for W, H in SIZES:
        if len(d) == W * H * 3:
            png(f[:-4] + '.png', d, W, H)
            os.remove(f)
            break
    else:
        print('tamanho desconhecido:', f, len(d))
