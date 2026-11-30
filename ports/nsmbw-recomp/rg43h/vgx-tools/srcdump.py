import struct, sys, os
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
with open(src, 'rb') as f:
    assert f.read(8) == b'MKWSRC01'
    ver, n = struct.unpack('<ii', f.read(8))
    for _ in range(n):
        addr, plen = struct.unpack('<Ii', f.read(8))
        path = f.read(plen).decode()
        slen, = struct.unpack('<i', f.read(4)); f.read(32)
        data = f.read(slen)
        with open(os.path.join(out, '%08X.cpp' % addr), 'ab') as g: g.write(data)
print(n)
