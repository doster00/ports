import struct, sys, collections
d = open(sys.argv[1], 'rb').read()
pos = 0; rows = []
DIM = {1:'buffer',2:'tex1d',3:'tex1darr',4:'tex2d',5:'tex2darr',6:'tex2dms',8:'tex3d',9:'cube'}
dims = collections.Counter(); itypes = collections.Counter()
while True:
    i = d.find(b'DXBC', pos)
    if i < 0: break
    total, n = struct.unpack_from('<II', d, i + 24)
    offs = struct.unpack_from('<%dI' % n, d, i + 32)
    ch = {d[i+o:i+o+4]: d[i+o+8:i+o+8+struct.unpack_from('<I', d, i+o+4)[0]] for o in offs}
    st = struct.unpack_from('<37I', ch[b'STAT'])
    rdef = ch[b'RDEF']; nb, cbo, nr, ro = struct.unpack_from('<IIII', rdef, 0)
    srv = 0
    for r in range(nr):
        f = struct.unpack_from('<8I', rdef, ro + 32 * r)  # name,type,ret,dim,samples,bind,count,flags
        itypes[f[1]] += 1
        if f[1] == 2: srv += 1; dims[DIM.get(f[3], f[3])] += 1
    rows.append((st[0], st[2] + st[3], st[17] if len(st) > 17 else 0, srv))
    pos = i + total
rows.sort()
print('shaders:', len(rows))
print('instrucoes: min %d, mediana %d, max %d, soma %d' % (rows[0][0], rows[len(rows)//2][0], rows[-1][0], sum(r[0] for r in rows)))
print('maiores (instr, temps, tex_normal, srvs):', rows[-6:])
print('srv por shader max:', max(r[3] for r in rows))
print('dimensoes das texturas lidas:', dict(dims))
print('tipos de recurso no RDEF (0=cbuffer 2=texture 3=sampler...):', dict(itypes))
