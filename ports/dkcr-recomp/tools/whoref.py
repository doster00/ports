#!/usr/bin/env python3
"""Who refers to an address: data words equal to it, branches to it, and lis+addi/ori pairs (up to 12
instructions apart, same register) that build it. whoref.py <main.dol> <hex address>..."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppcmap import Dol, sx

def main(dol_path, targets):
    d = Dol(dol_path)
    for t in (int(x, 16) for x in targets):
        print(f"== 0x{t:08x}")
        for base, sec in d.data:
            for k in range(0, len(sec) - 3, 4):
                if struct.unpack_from(">I", sec, k)[0] == t: print(f"   data word at 0x{base + k:08x}")
        for base, sec in d.text:
            for k in range(0, len(sec) - 3, 4):
                w = struct.unpack_from(">I", sec, k)[0]
                op = w >> 26
                if op in (16, 18):
                    off = sx(w & 0xFFFC, 16) if op == 16 else sx(w & 0x03FFFFFC, 26)
                    tt = (off + (0 if w & 2 else base + k)) & 0xFFFFFFFF
                    if tt == t: print(f"   {'bc' if op == 16 else 'b'}{'l' if w & 1 else ''} at 0x{base + k:08x}")
                if op == 15 and ((w >> 16) & 31) == 0:
                    reg, hi = (w >> 21) & 31, (w & 0xFFFF) << 16
                    for j in range(1, 13):
                        if k + 4 * j + 4 > len(sec): break
                        v2 = struct.unpack_from(">I", sec, k + 4 * j)[0]
                        o2 = v2 >> 26
                        if o2 == 14 and ((v2 >> 16) & 31) == reg:
                            v = (hi + sx(v2 & 0xFFFF, 16)) & 0xFFFFFFFF
                        elif o2 == 24 and ((v2 >> 21) & 31) == reg:
                            v = (hi | (v2 & 0xFFFF)) & 0xFFFFFFFF
                        else:
                            continue
                        if v == t: print(f"   lis at 0x{base + k:08x} + insn at 0x{base + k + 4 * j:08x} builds it")
                        break

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:])
