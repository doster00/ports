"""Lista objetos de um arquivo serializado Unity (formato 22, Unity 2022.3, sem type tree). Só lê.
Uso: python sf_list.py <arquivo> [pathID para hexdump]"""
import struct, sys
d = open(sys.argv[1], 'rb').read()
be = lambda o, f: struct.unpack_from('>' + f, d, o)[0]
ver = be(8, 'I'); assert ver >= 22, ver
endian = d[16]; meta_size = be(20, 'I'); fsize = be(24, 'Q'); data_off = be(32, 'Q')
E = '<' if endian == 0 else '>'
o = 48
r = lambda f: struct.unpack_from(E + f, d, o)[0]
def cstr():
    global o
    e = d.index(b'\0', o); s = d[o:e].decode(); o = e + 1; return s
uv = cstr(); plat = r('I'); o += 4; tt = d[o]; o += 1
nt = r('i'); o += 4
types = []
for i in range(nt):
    cid = r('i'); o += 4; o += 1; sti = r('h'); o += 2
    if cid == 114: o += 16
    o += 16
    types.append((cid, sti))
no = r('i'); o += 4
objs = []
for i in range(no):
    o = (o + 3) & ~3
    pid = r('q'); o += 8; start = r('Q'); o += 8; size = r('I'); o += 4; ti = r('i'); o += 4
    objs.append((pid, data_off + start, size, types[ti][0], types[ti][1]))
nsc = r('i'); o += 4
scripts = []
for i in range(nsc):
    fi = r('i'); o += 4; o = (o + 3) & ~3; li = r('q'); o += 8; scripts.append((fi, li))
nex = r('i'); o += 4
ext = []
for i in range(nex):
    cstr(); o += 16; o += 4; p = cstr(); ext.append(p)
print('unity', uv, 'typetree', tt, 'objetos', no, 'externos', ext)
for pid, st, sz, cid, sti in objs:
    print('pathID %6d classe %4d off %#7x tam %5d script_idx %d' % (pid, cid, st, sz, sti))
if len(sys.argv) > 2:
    want = int(sys.argv[2])
    for pid, st, sz, cid, sti in objs:
        if pid == want:
            b = d[st:st + sz]
            for i in range(0, len(b), 16): print('%04x %s' % (i, b[i:i+16].hex(' ')))
