#!/usr/bin/env python3
"""Summary of functions: size, calls in order, and the globals they touch - small-data variables
(offsets from r13 / r2), low-memory system globals (0x8000xxxx) and absolute addresses built with
lis+offset - each marked r (read) / w (written), with access width. Enough to recognise SDK
functions by their shape without reading the code.
fnsum.py <main.dol> <analysis dir> <hex function address>...   (or a range: from-to)"""
import csv, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppcmap import Dol, sx

LOAD = {32: 4, 33: 4, 34: 1, 35: 1, 40: 2, 41: 2, 42: 2, 43: 2, 48: 4, 50: 8}
STORE = {36: 4, 37: 4, 38: 1, 39: 1, 44: 2, 45: 2, 52: 4, 54: 8}

def main(dol_path, analysis, specs):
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
    todo = []
    for s in specs:
        if "-" in s:
            lo, hi = (int(x, 16) for x in s.split("-"))
            todo += sorted(a for a in size if lo <= a < hi)
        else:
            todo.append(int(s, 16))
    for f in todo:
        if f not in size: print(f"{f:08x}: not a function start"); continue
        calls, acc, hi, indirect = [], {}, {}, 0
        def note(key, kind, width):
            a = acc.setdefault(key, set()); a.add(f"{kind}{width}")
        for pc in range(f, f + size[f], 4):
            w = dol.word(pc)
            if w is None: continue
            op = w >> 26; rd = (w >> 21) & 31; ra = (w >> 16) & 31; d = sx(w & 0xFFFF, 16)
            if op == 18:
                t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                if (w & 1) or not (f <= t < f + size[f]):
                    calls.append(names.get(t, f"{t:08x}") + ("" if w & 1 else "(tail)"))
            elif op == 19 and ((w >> 1) & 0x3FF) == 528: indirect += 1
            elif op == 15 and ra == 0: hi[rd] = (w & 0xFFFF) << 16
            elif op in LOAD or op in STORE:
                kind = "r" if op in LOAD else "w"; width = LOAD.get(op) or STORE.get(op)
                if ra == 13: note(f"r13{d:+d}", kind, width)
                elif ra == 2: note(f"r2{d:+d}", kind, width)
                elif ra in hi: note(f"0x{(hi[ra] + d) & 0xFFFFFFFF:08x}", kind, width)
            elif op == 14 and ra in hi and rd != ra:
                hi[rd] = (hi[ra] + d) & 0xFFFFFFFF          # addi rD, rA(lis), lo: an address; later d(rD) is base+d
            elif op == 14 and ra in hi and rd == ra:
                hi[rd] = (hi[ra] + d) & 0xFFFFFFFF
            elif op == 14 and ra == 13: note(f"&r13{d:+d}", "a", "")
            elif rd in hi and op in (14, 15, 24, 31, 21, 32, 34, 40, 42):
                del hi[rd]                                   # register overwritten
        seen = []
        for x in calls:
            if x not in seen: seen.append(x)
        print(f"{f:08x} {names.get(f, ''):28} {size[f]:>4} bytes  indirect {indirect}")
        print("    calls: " + (", ".join(seen) or "-"))
        print("    globals: " + (", ".join(f"{k}:{'/'.join(sorted(v))}" for k, v in sorted(acc.items())) or "-"))

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3:])
