#!/usr/bin/env python3
"""Queries on the function map.  fn.py <main.dol> <analysis dir> <hex address>...
For each address: the function that contains it, its callers and its callees (direct `bl`/tail `b`),
with the names from analysis/symbols.csv when known (addr,name per line)."""
import bisect, csv, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppcmap import Dol, sx

def main(dol_path, analysis, addrs):
    dol = Dol(dol_path)
    rows = list(csv.DictReader(open(os.path.join(analysis, "functions.csv"))))
    starts = sorted(int(r["start"], 16) for r in rows)
    size = {int(r["start"], 16): int(r["size"]) for r in rows}
    names = {}
    sym = os.path.join(analysis, "symbols.csv")
    if os.path.exists(sym):
        for line in open(sym):
            p = line.strip().split(",")
            if len(p) >= 2 and not line.startswith("#"):
                try: names[int(p[0], 16)] = p[1]
                except ValueError: pass
    def containing(a):
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and starts[i] <= a < starts[i] + size[starts[i]]: return starts[i]
        return None
    def label(a):
        return f"fn_{a:08x}" + (f" ({names[a]})" if a in names else "")
    calls = {}      # caller function -> set of callee starts ; and reverse
    rev = {}
    for s in starts:
        for pc in range(s, s + size[s], 4):
            w = dol.word(pc)
            if w is None or (w >> 26) != 18: continue
            t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
            if (w & 1) or not (s <= t < s + size[s]):
                if t in size:
                    calls.setdefault(s, []).append(t)
                    rev.setdefault(t, set()).add(s)
    for a in addrs:
        a = int(a, 16)
        f = containing(a)
        if f is None: print(f"0x{a:08x}: not inside a mapped function"); continue
        cs = calls.get(f, [])
        seen = []
        for t in cs:
            if t not in seen: seen.append(t)
        print(f"0x{a:08x}: in {label(f)}, {size[f]} bytes (+0x{a - f:x})")
        print("   callers (%d): %s" % (len(rev.get(f, ())), ", ".join(label(x) for x in sorted(rev.get(f, ()))[:14])))
        print("   callees in order (%d distinct): %s" % (len(seen), ", ".join(label(x) for x in seen[:30])))

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3:])
