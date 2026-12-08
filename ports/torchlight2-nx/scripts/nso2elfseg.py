#!/usr/bin/env python3
"""Descomprime um NSO (Switch) em segmentos crus: <out>.text/.rodata/.data + info.
Uso: nso2elfseg.py arquivo.nso prefixo_saida"""
import struct, sys, json

def lz4_block(src, size):
    dst = bytearray(); i = 0; n = len(src)
    while i < n:
        tok = src[i]; i += 1
        lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1; lit += b
                if b != 255: break
        dst += src[i:i+lit]; i += lit
        if i >= n: break
        off = src[i] | (src[i+1] << 8); i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1; ml += b
                if b != 255: break
        ml += 4
        st = len(dst) - off
        for k in range(ml): dst.append(dst[st + k])
    assert len(dst) == size, (len(dst), size)
    return bytes(dst)

d = open(sys.argv[1], 'rb').read()
assert d[:4] == b'NSO0'
flags = struct.unpack_from('<I', d, 0xC)[0]
info = {'flags': flags, 'segments': {}}
for idx, name in enumerate(('text', 'rodata', 'data')):
    foff, moff, size = struct.unpack_from('<III', d, 0x10 + idx * 0x10)
    csize = struct.unpack_from('<I', d, 0x60 + idx * 4)[0]
    raw = d[foff:foff + csize]
    seg = lz4_block(raw, size) if flags & (1 << idx) else raw
    open(f'{sys.argv[2]}.{name}', 'wb').write(seg)
    info['segments'][name] = {'mem_offset': moff, 'size': size}
info['bss_size'] = struct.unpack_from('<I', d, 0x3C)[0]
info['build_id'] = d[0x40:0x60].hex()
json.dump(info, open(f'{sys.argv[2]}.json', 'w'), indent=1)
print(json.dumps(info))
