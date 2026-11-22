#!/usr/bin/env python3
"""Lists the functions in an address range: size, number of direct callers, callees, known name.
fnrange.py <main.dol> <analysis dir> <hex from> <hex to>"""
import csv, os, sys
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
    callers, callees = {}, {}
    for s, n in size.items():
        for pc in range(s, s + n, 4):
            w = dol.word(pc)
            if w is None or (w >> 26) != 18: continue
            t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
            if t in size and ((w & 1) or not (s <= t < s + n)):
                callers.setdefault(t, set()).add(s)
                callees.setdefault(s, []).append(t)
    for s in sorted(a for a in size if lo <= a < hi):
        cs = []
        for t in callees.get(s, []):
            if t not in cs: cs.append(t)
        inside = [f"{t:08x}" for t in cs if lo <= t < hi]
        print(f"{s:08x} {size[s]:>5} bytes  callers {len(callers.get(s, ())):>3}  calls-in-range [{' '.join(inside)}]  {names.get(s, '')}")

if __name__ == "__main__":
    main(*sys.argv[1:5])
