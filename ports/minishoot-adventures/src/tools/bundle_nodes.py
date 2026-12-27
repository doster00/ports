"""Lista os nós (arquivos internos) de bundles UnityFS com tamanho descomprimido. Só lê.
Uso: python bundle_nodes.py <pasta ou arquivos .bundle>   → por bundle: CAB serializado, .resS (texturas/malhas), .resource (áudio/vídeo)"""
import os, struct, sys, collections
def lz4(src, n):
    dst = bytearray(); i = 0
    while i < len(src):
        t = src[i]; i += 1; l = t >> 4
        if l == 15:
            while True:
                b = src[i]; i += 1; l += b
                if b != 255: break
        dst += src[i:i + l]; i += l
        if i >= len(src): break
        off = src[i] | (src[i + 1] << 8); i += 2; m = (t & 15)
        if m == 15:
            while True:
                b = src[i]; i += 1; m += b
                if b != 255: break
        m += 4; s = len(dst) - off
        if off >= m: dst += dst[s:s + m]
        else:
            for k in range(m): dst.append(dst[s + k])
    return bytes(dst)
def nodes(p):
    full = open(p, 'rb').read()
    o = full.index(b'\0') + 1; fmt = struct.unpack_from('>I', full, o)[0]; o += 4
    for _ in range(2): o = full.index(b'\0', o) + 1
    size, csz, usz, flags = struct.unpack_from('>qIII', full, o); o += 20
    if fmt >= 7: o = (o + 15) & ~15
    bi = full[-csz:] if flags & 0x80 else full[o:o + csz]
    raw = bi if flags & 0x3f == 0 else lz4(bi, usz)
    n = struct.unpack_from('>i', raw, 16)[0]; q = 20
    for _ in range(n): q += 10
    nn = struct.unpack_from('>i', raw, q)[0]; q += 4; out = []
    for _ in range(nn):
        off, sz, fl = struct.unpack_from('>qqI', raw, q); q += 20
        e = raw.index(b'\0', q); name = raw[q:e].decode(); q = e + 1
        out.append((name, sz))
    return out
args = sys.argv[1:]
files = [os.path.join(args[0], f) for f in os.listdir(args[0])] if os.path.isdir(args[0]) else args
tot = collections.Counter(); rows = []
for p in files:
    k = collections.Counter()
    for name, sz in nodes(p):
        kind = 'resS' if name.endswith('.resS') else 'resource' if name.endswith('.resource') else 'sharedAssets' if name.endswith('.sharedAssets') else 'serializado'
        k[kind] += sz; tot[kind] += sz
    rows.append((sum(k.values()), os.path.basename(p)[:12], k))
for s, b, k in sorted(rows, reverse=True)[:15]:
    print('%s %7.1f MB  ' % (b, s / 1e6) + '  '.join('%s %.1f' % (x, y / 1e6) for x, y in k.most_common()))
print('TOTAL', '  '.join('%s %.1f MB' % (x, y / 1e6) for x, y in tot.most_common()))
