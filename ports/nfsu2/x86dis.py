import sys, struct
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
nsec = struct.unpack_from('<H', d, pe + 6)[0]
opt = struct.unpack_from('<H', d, pe + 20)[0]
base = struct.unpack_from('<I', d, pe + 24 + 28)[0]
secs = []
for i in range(nsec):
    o = pe + 24 + opt + 40 * i
    vs, va, rs, ro = struct.unpack_from('<IIII', d, o + 8)
    secs.append((base + va, max(vs, rs), ro, rs))
def off(v):
    for va, vs, ro, rs in secs:
        if va <= v < va + rs: return ro + v - va
    raise SystemExit('addr %#x fora' % v)
md = Cs(CS_ARCH_X86, CS_MODE_32)
for spec in sys.argv[2:]:
    a, b = [int(x, 16) for x in spec.split('-')]
    print('---', spec)
    for i in md.disasm(d[off(a):off(b)], a):
        print('%06x  %-22s %s %s' % (i.address, i.bytes.hex(), i.mnemonic, i.op_str))
