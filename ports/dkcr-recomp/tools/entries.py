#!/usr/bin/env python3
"""Entry points of a library region: functions inside [lo, hi) that are called (bl/tail b) from code
outside it, with the number of outside call sites and callers, plus the ones only reached by pointer
(their address stored in data). Tells how much of a library's API the rest of the program uses.
entries.py <main.dol> <analysis dir> <hex lo> <hex hi>"""
import csv, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppcmap import Dol, sx

def main(dol_path, analysis, lo, hi):
    lo, hi = int(lo, 16), int(hi, 16)
    dol = Dol(dol_path)
    rows = list(csv.DictReader(open(os.path.join(analysis, "functions.csv"))))
    size = {int(r["start"], 16): int(r["size"]) for r in rows}
    names = {}
    sym = os.path.join(analysis, "symbols.csv")
    if os.path.exists(sym):
        for line in open(sym):
            p = line.strip().split(",")
            if len(p) >= 2 and not line.startswith("#"):
                try: names[int(p[0], 16)] = p[1]
                except ValueError: pass
    sites, callers = {}, {}
    for s, n in size.items():
        if lo <= s < hi: continue
        for pc in range(s, s + n, 4):
            w = dol.word(pc)
            if w is None or (w >> 26) != 18: continue
            t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
            if lo <= t < hi and t in size:
                sites[t] = sites.get(t, 0) + 1
                callers.setdefault(t, set()).add(s)
    ptr = set()
    for base, sec in dol.data:
        for k in range(0, len(sec) - 3, 4):
            v = struct.unpack_from(">I", sec, k)[0]
            if lo <= v < hi and v in size: ptr.add(v)
    inside = sorted(a for a in size if lo <= a < hi)
    print(f"{len(inside)} functions in 0x{lo:08x}-0x{hi:08x}; {len(sites)} called from outside; {len(ptr)} with their address in data")
    for a in sorted(sites, key=lambda a: -sites[a]):
        cs = sorted(callers[a])
        print(f"  {a:08x} {size[a]:>5}B  {sites[a]:>3} sites {len(cs):>3} callers  {names.get(a, ''):24} from {' '.join(f'{x:08x}' for x in cs[:6])}")
    only_ptr = sorted(ptr - set(sites))
    if only_ptr:
        print("  by pointer only: " + " ".join(f"{a:08x}" for a in only_ptr))

if __name__ == "__main__":
    main(*sys.argv[1:5])
