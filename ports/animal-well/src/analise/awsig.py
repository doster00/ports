import struct, sys, collections
d = open(sys.argv[1], 'rb').read()
pos = 0; outs = collections.Counter(); k = 0
def sig(c):
    n = struct.unpack_from('<I', c, 0)[0]; r = []
    for e in range(n):
        name, idx, sv, ctype, reg, mask = struct.unpack_from('<IIIIIB', c, 8 + 24 * e)
        r.append((c[name - 0:c.index(b'\0', name)].decode(), idx, sv, ctype, reg, mask))
    return r
while True:
    i = d.find(b'DXBC', pos)
    if i < 0: break
    total, n = struct.unpack_from('<II', d, i + 24)
    offs = struct.unpack_from('<%dI' % n, d, i + 32)
    ch = {d[i+o:i+o+4]: d[i+o+8:i+o+8+struct.unpack_from('<I', d, i+o+4)[0]] for o in offs}
    prog = struct.unpack_from('<I', ch[b'SHEX'], 0)[0] >> 16
    if prog == 1: print('VS #%d em %#x' % (k, i), 'ISGN', sig(ch[b'ISGN']), 'OSGN', sig(ch[b'OSGN']))
    else: outs[str(sig(ch[b'OSGN']))] += 1; 
    if k < 2 and prog == 0: print('PS ISGN', sig(ch[b'ISGN']))
    k += 1; pos = i + total
print(outs)
