#!/usr/bin/env python3
"""Finds C strings in the DOL's data that match a pattern and the functions that reference them
(lis/addi or r13/r2-relative addi pairs are resolved for the absolute lis+addi form only).
strrefs.py <main.dol> <analysis dir> <regex>"""
import bisect, csv, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppcmap import Dol, sx

def main(dol_path, analysis, pattern):
    dol = Dol(dol_path)
    rx = re.compile(pattern.encode())
    found = {}
    for base, sec in dol.data + dol.text:
        for m in re.finditer(rb"[\x20-\x7e]{3,}", sec):
            if rx.search(m.group()):
                found[base + m.start()] = m.group().decode()
    rows = list(csv.DictReader(open(os.path.join(analysis, "functions.csv"))))
    starts = sorted(int(r["start"], 16) for r in rows)
    size = {int(r["start"], 16): int(r["size"]) for r in rows}
    refs = {a: set() for a in found}
    for s in starts:
        hi = {}
        for pc in range(s, s + size[s], 4):
            w = dol.word(pc)
            if w is None: continue
            op = w >> 26
            if op == 15 and ((w >> 16) & 31) == 0:
                hi[(w >> 21) & 31] = (w & 0xFFFF) << 16
            elif op == 14 and ((w >> 16) & 31) in hi:
                a = (hi[(w >> 16) & 31] + sx(w & 0xFFFF, 16)) & 0xFFFFFFFF
                # a string may be referenced at its start or as base+offset of a string block
                if a in refs: refs[a].add(s)
    for a in sorted(found):
        fs = ", ".join(f"fn_{x:08x}" for x in sorted(refs[a])[:8])
        print(f"0x{a:08x} {found[a][:60]!r:64} <- {fs or '-'}")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
