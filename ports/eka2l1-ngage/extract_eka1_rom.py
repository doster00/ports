#!/usr/bin/env python3
"""Extracts the file system of an EKA1 (Symbian 6.x, e.g. Nokia N-Gage) ROM dump into a folder,
the way EKA2L1 lays out data/drives/z/<firmcode>/ for a ROM-only device.

usage: extract_eka1_rom.py <SYM.ROM> <output dir>

EKA1 ROM: TRomHeader has iRomBase at 0x8C, iRomSize at 0x90, iRomRootDirectoryList at 0x94.
TRomRootDirectoryList = count, then (hardware variant, address) pairs. TRomDir = size, entries.
TRomEntry = size(4) address(4) attributes(1) name length in characters(1) UTF-16LE name, 4-aligned.
"""
import os
import struct
import sys

ATT_DIR = 0x10


def main():
    rom_path, out = sys.argv[1], sys.argv[2]
    data = open(rom_path, 'rb').read()
    base, size, root_list = struct.unpack_from('<3I', data, 0x8C)
    if base != 0x50000000 or not (base <= root_list < base + len(data)):
        sys.exit('not an EKA1 ROM this tool understands (base %#x, root list %#x)' % (base, root_list))
    print('rom base %#x size %#x (file %#x) root list %#x' % (base, size, len(data), root_list))

    def off(addr):
        o = addr - base
        if not (0 <= o < len(data)):
            raise ValueError('address %#x outside the ROM' % addr)
        return o

    files = dirs = skipped = 0
    seen = set()

    def walk(dir_addr, path):
        nonlocal files, dirs, skipped
        if dir_addr in seen:
            return
        seen.add(dir_addr)
        o = off(dir_addr)
        dir_size = struct.unpack_from('<I', data, o)[0]
        p, end = o + 4, o + 4 + dir_size
        os.makedirs(path, exist_ok=True)
        while p < end:
            esize, eaddr, att, nlen = struct.unpack_from('<IIBB', data, p)
            name = data[p + 10:p + 10 + nlen * 2].decode('utf-16-le')
            p += (10 + nlen * 2 + 3) & ~3
            if not name or '/' in name or '\\' in name or name in ('.', '..'):
                skipped += 1
                continue
            target = os.path.join(path, name.lower())
            if att & ATT_DIR:
                dirs += 1
                walk(eaddr, target)
            else:
                try:
                    start = off(eaddr) if esize else 0
                    blob = data[start:start + esize]
                except ValueError:
                    skipped += 1
                    continue
                with open(target, 'wb') as f:
                    f.write(blob)
                files += 1

    count = struct.unpack_from('<I', data, off(root_list))[0]
    print('root directories:', count)
    for i in range(count):
        variant, addr = struct.unpack_from('<II', data, off(root_list) + 4 + i * 8)
        print('  variant %#x at %#x' % (variant, addr))
        walk(addr, out)
    print('extracted %d files in %d directories (%d entries skipped) to %s' % (files, dirs, skipped, out))


if __name__ == '__main__':
    main()
