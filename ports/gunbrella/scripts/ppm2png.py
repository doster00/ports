"""PPM (P6) -> PNG sem PIL. Uso: ppm2png.py <arquivo.ppm>..."""
import struct, sys, zlib
def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
for path in sys.argv[1:]:
    b = open(path, "rb").read()
    parts = b.split(maxsplit=4)
    w, h, data = int(parts[1]), int(parts[2]), parts[4]
    raw = b"".join(b"\0" + data[y * w * 3:(y + 1) * w * 3] for y in range(h))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
    open(path[:-4] + ".png", "wb").write(png)
    print(path[:-4] + ".png", w, h)
