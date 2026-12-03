import struct, sys, collections, hashlib

path = sys.argv[1]
data = open(path, 'rb').read()

# ---- PE imports ----
def pe_imports(d):
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    imp_rva = struct.unpack_from('<I', d, opt + 112 + 8)[0]  # PE32+: data dirs at 112
    secs = []
    for i in range(nsec):
        s = opt + optsz + 40 * i
        name = d[s:s+8].rstrip(b'\0').decode()
        vsz, va, rsz, raw = struct.unpack_from('<IIII', d, s + 8)
        secs.append((name, va, max(vsz, rsz), raw))
    def off(rva):
        for n, va, sz, raw in secs:
            if va <= rva < va + sz:
                return raw + rva - va
    def cstr(o):
        return d[o:d.index(b'\0', o)].decode('latin1')
    res = collections.OrderedDict()
    o = off(imp_rva)
    while True:
        ilt, _, _, name, iat = struct.unpack_from('<IIIII', d, o)
        if name == 0: break
        dll = cstr(off(name)); fns = []
        t = off(ilt or iat)
        while True:
            e = struct.unpack_from('<Q', d, t)[0]
            if e == 0: break
            fns.append('#%d' % (e & 0xffff) if e >> 63 else cstr(off(e & 0x7fffffff) + 2))
            t += 8
        res[dll] = fns; o += 20
    return res, secs

imps, secs = pe_imports(data)
print('== secoes'); [print('  %-8s va=%08x tam=%d' % (n, va, sz)) for n, va, sz, raw in secs]
print('== importacoes')
for dll, fns in imps.items():
    if any(k in dll.lower() for k in ('d3d', 'dxgi', 'xaudio', 'xinput', 'd3dcompiler', 'dxcompiler')):
        print('  %s: %s' % (dll, ', '.join(fns)))
    else:
        print('  %s: %d funcoes' % (dll, len(fns)))

# ---- strings that hint at runtime shader compilation ----
for s in (b'D3DCompile', b'dxcompiler', b'DxcCreateInstance', b'.hlsl', b'cs_5_', b'ps_5_', b'vs_5_', b'ps_6_', b'vs_6_', b'cs_6_'):
    print('  string %-18s %d' % (s.decode(), data.count(s)))

# ---- DXBC containers ----
RANGE = {0: 'SRV', 1: 'UAV', 2: 'CBV', 3: 'SAMPLER'}
def parse_rts0(c):
    ver, npar, poff, nstat, soff = struct.unpack_from('<IIIII', c, 0)
    flags = struct.unpack_from('<I', c, 20)[0]
    out = {'ver': ver, 'params': [], 'static_samplers': nstat, 'flags': flags}
    for i in range(npar):
        ptype, vis, off = struct.unpack_from('<III', c, poff + 12 * i)
        if ptype == 0:  # descriptor table
            nr, roff = struct.unpack_from('<II', c, off)
            rs = []
            for j in range(nr):
                rsz = 24 if ver >= 2 else 20
                f = struct.unpack_from('<IIIII', c, roff + rsz * j)
                rs.append((RANGE.get(f[0], f[0]), f[1], f[2], f[3]))  # type, num, base reg, space
            out['params'].append(('table', rs))
        elif ptype == 1:
            out['params'].append(('32bit consts', struct.unpack_from('<III', c, off)))
        else:
            out['params'].append((['', '', 'CBV root', 'SRV root', 'UAV root'][ptype], struct.unpack_from('<II', c, off)))
    return out

shaders = []
pos = 0
while True:
    i = data.find(b'DXBC', pos)
    if i < 0: break
    pos = i + 4
    try:
        total, nchunks = struct.unpack_from('<II', data, i + 24)
        if not (32 < total < 4_000_000 and 0 < nchunks < 32): continue
        offs = struct.unpack_from('<%dI' % nchunks, data, i + 32)
        chunks = {}
        for o in offs:
            tag = data[i + o:i + o + 4]; sz = struct.unpack_from('<I', data, i + o + 4)[0]
            chunks[tag.decode('latin1')] = data[i + o + 8:i + o + 8 + sz]
    except Exception:
        continue
    shaders.append((i, total, chunks))
    pos = i + total

print('== contêineres DXBC: %d' % len(shaders))
kinds = collections.Counter()
models = collections.Counter()
unbounded = []
rootsigs = collections.OrderedDict()
maxreg = collections.Counter()
for i, total, ch in shaders:
    kinds[' '.join(sorted(ch))] += 1
    if 'DXIL' in ch:
        prog = struct.unpack_from('<I', ch['DXIL'], 0)[0]
        models['DXIL %s_%d_%d' % ('ps vs gs hs ds cs'.split()[min(prog >> 16, 5)], (prog >> 4) & 0xf, prog & 0xf)] += 1
    for k in ('SHEX', 'SHDR'):
        if k in ch:
            prog = struct.unpack_from('<I', ch[k], 0)[0]
            models['SM%d.%d %s' % ((prog >> 4) & 0xf, prog & 0xf, 'ps vs gs hs ds cs'.split()[min(prog >> 16, 5)])] += 1
    if 'RTS0' in ch:
        h = hashlib.sha1(ch['RTS0']).hexdigest()[:10]
        rootsigs.setdefault(h, (parse_rts0(ch['RTS0']), 0))
        rootsigs[h] = (rootsigs[h][0], rootsigs[h][1] + 1)
    if 'PSV0' in ch:
        p = ch['PSV0']
        infosz = struct.unpack_from('<I', p, 0)[0]
        o = 4 + infosz
        nres = struct.unpack_from('<I', p, o)[0]
        if nres:
            bsz = struct.unpack_from('<I', p, o + 4)[0]
            for r in range(nres):
                rtype, space, lo, hi = struct.unpack_from('<IIII', p, o + 8 + bsz * r)
                if hi == 0xffffffff or hi - lo > 64:
                    unbounded.append((hex(i), rtype, space, lo, hi))
                maxreg[rtype] = max(maxreg[rtype], hi - lo + 1)
for k, v in kinds.most_common(): print('  chunks %-40s %d' % (k, v))
for k, v in models.most_common(): print('  modelo %-20s %d' % (k, v))
print('== root signatures distintas: %d' % len(rootsigs))
for h, (rs, n) in rootsigs.items():
    print('  %s (em %d shaders) v%d flags=%#x samplers estaticos=%d' % (h, n, rs['ver'], rs['flags'], rs['static_samplers']))
    for p in rs['params']:
        print('     ', p)
print('== recursos com intervalo ilimitado ou >64 (bindless): %d' % len(unbounded))
for u in unbounded[:20]: print('  ', u)
print('== maior faixa por tipo de recurso PSV0 (tipo: qtd)', dict(maxreg))
