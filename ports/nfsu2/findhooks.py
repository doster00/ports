#!/usr/bin/env python3
"""Finds, in nfsu2.aarch64, the call sites that pass a given guest address to recomp_hook
(movz w0,#lo ; movk w0,#hi,lsl#16 ; ... bl recomp_hook) and names the enclosing symbol."""
import bisect
import struct
import subprocess
import sys

BIN = '/roms/ports/nfsu2/nfsu2.aarch64'
data = open(BIN, 'rb').read()
# ELF64 program headers: map file offset -> vaddr for the executable segment
phoff = struct.unpack_from('<Q', data, 0x20)[0]
phentsize, phnum = struct.unpack_from('<HH', data, 0x36)
segs = []
for i in range(phnum):
    p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz = struct.unpack_from('<IIQQQQ', data, phoff + i * phentsize)
    if p_type == 1:
        segs.append((p_offset, p_vaddr, p_filesz, p_flags))


def vaddr(off):
    for o, v, s, f in segs:
        if o <= off < o + s:
            return v + off - o
    return None


syms = []
for line in subprocess.check_output(['nm', '-n', BIN], text=True).splitlines():
    p = line.split()
    if len(p) == 3 and p[1] in 'tT':
        syms.append((int(p[0], 16), p[2]))
addrs = [a for a, _ in syms]


def sym(v):
    i = bisect.bisect_right(addrs, v) - 1
    return '%s+%#x' % (syms[i][1], v - syms[i][0]) if i >= 0 else '?'


HOOK = next(a for a, n in syms if n == 'recomp_hook')
for g in [int(x, 16) for x in sys.argv[1:]]:
    lo, hi = g & 0xffff, g >> 16
    found = []
    for rd in range(0, 31):
        movz = struct.pack('<I', 0x52800000 | (lo << 5) | rd)
        movk = struct.pack('<I', 0x72a00000 | (hi << 5) | rd)
        pat = movz + movk
        i = data.find(pat)
        while i >= 0:
            v = vaddr(i)
            if v is not None:
                # is there a bl recomp_hook within the next 12 instructions?
                calls = False
                for k in range(2, 14):
                    ins = struct.unpack_from('<I', data, i + 4 * k)[0]
                    if ins >> 26 == 0x25:  # bl
                        imm = ins & 0x3ffffff
                        if imm & 0x2000000:
                            imm -= 0x4000000
                        if v + 4 * k + imm * 4 == HOOK:
                            calls = True
                            break
                found.append((v, rd, calls))
            i = data.find(pat, i + 4)
    print('guest %#x:' % g, len(found), 'ocorrencias')
    for v, rd, calls in found[:6]:
        print('   %#x w%d %s  em %s' % (v, rd, 'chama recomp_hook' if calls else '(sem bl recomp_hook perto)', sym(v)))
