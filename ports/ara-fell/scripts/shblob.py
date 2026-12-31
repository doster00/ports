"""Lista as entradas de shader D3D11 que não seguem o layout (4 ints, 2 listas de palavras-chave). uso: shblob.py data.unity3d"""
import UnityPy, sys, struct, lz4.block, collections
env = UnityPy.load(sys.argv[1]); seen = collections.Counter(); shown = 0
i32 = lambda d, p: struct.unpack_from('<i', d, p)[0]
def strs(d, p):
    n = i32(d, p); p += 4
    if not 0 <= n < 4096: return None
    o = []
    for _ in range(n):
        k = i32(d, p)
        if not 1 <= k < 1024 or p + 4 + k > len(d): return None
        o.append(d[p+4:p+4+k]); p = (p + 4 + k + 3) & ~3
    return o, p
def parse(d):
    p = 24; ks = []
    for _ in range(2):
        r = strs(d, p)
        if r is None: return None
        ks.append(r[0]); p = r[1]
    n = i32(d, p); p += 4
    if n < 0 or p + n > len(d): return None
    return ks, n, d[p:p+min(n, 80)]
for o in env.objects:
    if o.type.name != 'Shader': continue
    t = o.read_typetree(); name = t['m_ParsedForm']['m_Name']; blob = bytes(t['compressedBlob'])
    for pl, of, cl, dl in zip(t['platforms'], t['offsets'], t['compressedLengths'], t['decompressedLengths']):
        L = lambda x: x if isinstance(x, list) else [x]
        for a, b, c in zip(L(of), L(cl), L(dl)):
            d = lz4.block.decompress(blob[a:a+b], uncompressed_size=c); n = i32(d, 0)
            for i in range(n):
                off, ln = struct.unpack_from('<ii', d, 4 + 8 * i); e = d[off:off+ln]; r = parse(e) if ln >= 28 else None
                gt = i32(e, 4) if ln >= 8 else None; ok = r is not None; seen[(pl, i32(e, 0) if ln >= 4 else None, gt, ok)] += 1
                if not ok:
                    print('RUIM', name, 'plat', pl, 'n', n, 'i', i, 'off', off, 'len', ln, 'blob', c, 'tab', d[:4+8*min(n,6)].hex())
                    if shown < 4: shown += 1; print(e[:240].hex(' ', 4)); print(e[:240])
for k, v in sorted(seen.items(), key=str): print(k, v)
