from pathlib import Path
import struct,zlib
root=Path(__file__).resolve().parent
data=(root/'menu.ppm').read_bytes()
magic,dimensions,maximum,pixels=data.split(b'\n',3)
assert magic==b'P6' and maximum==b'255'
w,h=map(int,dimensions.split())
assert len(pixels)==w*h*3
def chunk(kind, payload):
    return struct.pack('>I',len(payload))+kind+payload+struct.pack('>I',zlib.crc32(kind+payload)&0xffffffff)
rows=b''.join(b'\0'+pixels[i*w*3:(i+1)*w*3] for i in range(h))
(root/'menu.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b''))
