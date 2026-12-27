#!/usr/bin/env python3
"""psy-dis.py ADDR|callers:ADDR [n]: desmonta uma função do Psychonauts.exe (cópia do usuário) ou lista quem a chama. (25/12/2026; WSL)"""
import sys, os, csv, struct, bisect
sys.path.insert(0, os.path.expanduser('~/work/psychonauts-nx/build/recomp-deps'))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
E = '/mnt/c/Program Files (x86)/Steam/steamapps/common/Psychonauts/Psychonauts.exe'; b = open(E, 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]; n = struct.unpack_from('<H', b, pe + 6)[0]; o = pe + 24 + struct.unpack_from('<H', b, pe + 20)[0]; base = struct.unpack_from('<I', b, pe + 52)[0]
S = [struct.unpack_from('<8sIIII', b, o + 40 * i) for i in range(n)]
def off(va):
    r = va - base
    for _, vs, v, rs, p in S:
        if v <= r < v + rs: return p + r - v
fn = sorted((int(r['address'], 16), int(r['size']), r['name']) for r in csv.DictReader(open(os.path.expanduser('~/work/psychonauts-nx/references/psychonauts-decomp/engine/functions.csv'))))
A = [f[0] for f in fn]; md = Cs(CS_ARCH_X86, CS_MODE_32)
def fof(va):
    f = fn[max(0, bisect.bisect_right(A, va) - 1)]; return f
def lab(va): f = fof(va); return '%x%s' % (f[0], ('=' + f[2]) if f[2] else '')
for a in sys.argv[1:]:
    if a.startswith('callers:'):
        t = int(a[8:], 16); v0 = base + S[0][2]; d = b[S[0][4]:S[0][4] + S[0][3]]; r = {}
        for i in range(len(d) - 5):
            if d[i] in (0xE8, 0xE9) and struct.unpack_from('<i', d, i + 1)[0] + v0 + i + 5 == t: r.setdefault(lab(v0 + i), []).append(hex(v0 + i))
        print(a, r); continue
    f = fof(int(a, 16)); print('== %x size %d %s' % f)
    for i in md.disasm(b[off(f[0]):off(f[0]) + f[1]], f[0]):
        s = i.op_str
        if i.mnemonic == 'call' and s.startswith('0x'): s = lab(int(s, 16))
        elif 'ptr [0x' in s:
            k = int(s.split('ptr [')[1].split(']')[0], 16) if '+' not in s.split('ptr [')[1].split(']')[0] else 0; q = off(k) if k else None
            if q and i.mnemonic.startswith('f'): s += '   ; %g' % struct.unpack_from('<f', b, q)[0]
        print('%x %s %s' % (i.address, i.mnemonic, s))
