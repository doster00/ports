#!/usr/bin/env python3
"""Assembles caves.s on the device and prints the patch list (offset, old, new) for patch169.py."""
import struct, subprocess
ORIG = '/roms/ports/nfsu2/nfsu2.aarch64.orig'
BASE = 0x4c8f68
subprocess.check_call(['as', '-o', '/tmp/caves.o', '/tmp/caves.s'])
subprocess.check_call(['ld', '-Ttext=%#x' % BASE, '--defsym', 'widescreen_hud=0x4c89c0', '-o', '/tmp/caves.elf', '/tmp/caves.o'])
subprocess.check_call(['objcopy', '-O', 'binary', '-j', '.text', '/tmp/caves.elf', '/tmp/caves.bin'])
code = open('/tmp/caves.bin', 'rb').read()
sym = {}
for l in subprocess.check_output(['nm', '/tmp/caves.elf'], text=True).splitlines():
    p = l.split()
    if len(p) == 3: sym[p[2]] = int(p[0], 16)
orig = open(ORIG, 'rb')
def old(va, n):
    orig.seek(va - 0x400000); return orig.read(n)
def bl(src, dst):
    return struct.pack('<I', 0x94000000 | (((dst - src) >> 2) & 0x3ffffff))
out = []
for name, start, end, limit in (('A', BASE, sym['endA'], 28), ('B', 0x4c91a0, sym['endB'], 23), ('C', 0x4c921c, sym['endC'], 24)):
    n = end - start
    assert n <= limit * 4, (name, n // 4, limit)
    out.append((start, old(start, n), code[start - BASE:end - BASE], 'routines %s' % name))
for site, cave, expect in ((0x158777c, 'cave1', '03200011'), (0x131cb28, 'cave3', None), (0x131cd30, 'cave3', None),
                           (0x156cd38, 'cave2', None), (0x10ac7e0, 'cave4', None)):
    o = old(site, 4)
    assert expect is None or o.hex() == expect
    out.append((site, o, bl(site, sym[cave]), 'bl %s' % cave))
def b(src, dst):
    return struct.pack('<I', 0x14000000 | (((dst - src) >> 2) & 0x3ffffff))
# the dispatcher must never fall into the routines: send those three ids to its exit
for site, dst in ((0x4c8f64, 0x4c9190), (0x4c919c, 0x4c8ea8), (0x4c9218, 0x4c9324)):
    out.append((site, old(site, 4), b(site, dst), 'b %#x (id no longer dispatched)' % dst))
for va, o, n, what in out:
    print("    (%#09x, bytes.fromhex('%s'),\n                bytes.fromhex('%s')),   # %s at %#x" % (va - 0x400000, o.hex(), n.hex(), what, va))
