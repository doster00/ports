"""uso (WSL): python3 strat.py <vaddr hex> ... -> string C no endereço virtual da .so do jogo"""
import os, struct, sys
SO = os.path.expanduser('~/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so')
d = open(SO, 'rb').read()
phoff, = struct.unpack_from('<Q', d, 0x20); phnum, = struct.unpack_from('<H', d, 0x38)
segs = []
for i in range(phnum):
    t, f, off, va, pa, fs, ms, al = struct.unpack_from('<IIQQQQQQ', d, phoff + i * 56)
    if t == 1: segs.append((va, off, fs))
for a in sys.argv[1:]:
    v = int(a, 16)
    for va, off, fs in segs:
        if va <= v < va + fs:
            o = off + v - va; e = d.index(b'\0', o)
            print(hex(v), repr(d[o:e].decode('latin1')))
            break
