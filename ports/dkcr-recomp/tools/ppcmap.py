#!/usr/bin/env python3
"""Function map of a Wii DOL (PowerPC, big-endian), for the static recompiler.

Seeds: the entry point, every `bl` target, tail-call targets, and words in the data sections that
point at code right after a function end (vtables, callbacks). Data words that point into the
middle of a function are kept apart as labels (Metrowerks switch tables are absolute addresses).
Each function runs from its seed to the first unconditional transfer that no earlier forward
branch jumps past, or to the next seed (fallthrough, e.g. the _savegpr_NN entry ladders).

Output: functions.csv (start,size,flags), labels.csv, and a summary on stdout.
"""
import bisect, struct, sys

def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v

class Dol:
    def __init__(self, path):
        d = open(path, "rb").read()
        offs = struct.unpack_from(">18I", d, 0x00)
        addrs = struct.unpack_from(">18I", d, 0x48)
        sizes = struct.unpack_from(">18I", d, 0x90)
        self.bss_addr, self.bss_size, self.entry = struct.unpack_from(">3I", d, 0xD8)
        self.text, self.data = [], []
        for i in range(18):
            if sizes[i]:
                (self.text if i < 7 else self.data).append((addrs[i], d[offs[i]:offs[i] + sizes[i]]))
        self.text.sort(); self.data.sort()

    def in_text(self, a):
        return any(b <= a < b + len(s) for b, s in self.text) and not (a & 3)

    def word(self, a):
        for b, s in self.text:
            if b <= a < b + len(s):
                return struct.unpack_from(">I", s, a - b)[0]
        return None

def terminator(w):
    """unconditional transfer that does not come back: b, blr, bctr, rfi"""
    op = w >> 26
    if op == 18 and not (w & 1):
        return True
    if op == 19:
        xo = (w >> 1) & 0x3FF
        bo = (w >> 21) & 0x1F
        if xo in (16, 528) and not (w & 1) and (bo & 0x14) == 0x14:
            return True
        if xo == 50:
            return True
    return False

def find_jump_tables(dol):
    """Metrowerks switch: cmplwi rN,max / bgt default / lis rX,tbl@ha / slwi r0,rN,2 / addi rX,rX,tbl@l /
    lwzx r0,rX,r0 / mtctr r0 / bctr. Returns {bctr pc: (table address, [targets])}."""
    data_ranges = [(b, b + len(s), s) for b, s in dol.data]
    def data_word(a):
        for b, e, s in data_ranges:
            if b <= a < e - 3: return struct.unpack_from(">I", s, a - b)[0]
        return None
    tables = {}
    for base, sec in dol.text:
        for k in range(0, len(sec) - 3, 4):
            if struct.unpack_from(">I", sec, k)[0] != 0x4E800420:       # bctr
                continue
            pc = base + k
            back = [dol.word(pc - 4 * i) for i in range(1, 25)]
            rt = None; lw = None
            for i, w in enumerate(back[:6]):
                if w is not None and (w & 0xFC1FFFFF) == 0x7C0903A6:     # mtctr rT
                    rt = (w >> 21) & 31; start_i = i; break
            if rt is None: continue
            for i in range(start_i + 1, min(start_i + 6, len(back))):
                w = back[i]
                if w is not None and (w >> 26) == 31 and ((w >> 1) & 0x3FF) == 23 and ((w >> 21) & 31) == rt:
                    lw = (i, (w >> 16) & 31, (w >> 11) & 31); break
            if lw is None: continue
            table = None; bound = None
            for i in range(lw[0] + 1, len(back)):
                w = back[i]
                if w is None: break
                op = w >> 26
                if table is None and op == 14 and ((w >> 21) & 31) in lw[1:] and ((w >> 16) & 31) != 0:
                    lo = sx(w & 0xFFFF, 16); src = (w >> 16) & 31
                    for j in range(i + 1, len(back)):
                        v = back[j]
                        if v is not None and (v >> 26) == 15 and ((v >> 21) & 31) == src and ((v >> 16) & 31) == 0:
                            table = (((v & 0xFFFF) << 16) + lo) & 0xFFFFFFFF; break
                if bound is None and op == 10:
                    bound = (w & 0xFFFF) + 1
                if table is not None and bound is not None: break
            if table is None or data_word(table) is None: continue
            targets = []
            n = 0
            while bound is None or n < bound:
                t = data_word(table + 4 * n)
                if t is None or not dol.in_text(t) or abs(t - pc) > 0x20000: break
                targets.append(t); n += 1
                if bound is None and n >= 1024: break
            if targets: tables[pc] = (table, targets)
    return tables

def main(path, outdir):
    dol = Dol(path)

    def looks_like_start(p, prev):
        if prev in (None, 0): return True
        w0 = dol.word(p) or 0
        if w0 == 0x7C0802A6 or (w0 >> 16) == 0x9421: return True       # mflr r0 / stwu r1,-n(r1)
        for k in range(16):
            w = dol.word(p + 4 * k)
            if w is None: return False
            if w == 0x4E800020: return True                          # blr first: a leaf function
            if (w >> 26) == 18 and not (w & 1): return False         # plain b first: a code fragment
            if w == 0x4E800420: return False                         # bctr
        return False

    seeds = {dol.entry: "entry"}
    jump_tables = find_jump_tables(dol)
    jt_words = set(t + 4 * i for t, tg in jump_tables.values() for i in range(len(tg)))
    jt_targets = set(a for _, tg in jump_tables.values() for a in tg)
    stats = dict(bl=0, bctr=0, bctrl=0, blrl=0, bcond=0)
    # pass 1: direct calls
    for base, sec in dol.text:
        for k in range(0, len(sec) - 3, 4):
            w = struct.unpack_from(">I", sec, k)[0]
            op = w >> 26
            if op == 18 and (w & 1):
                t = sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else base + k)
                t &= 0xFFFFFFFF
                if dol.in_text(t):
                    seeds.setdefault(t, "bl"); stats["bl"] += 1
            elif op == 19:
                xo = (w >> 1) & 0x3FF
                if xo == 528: stats["bctrl" if w & 1 else "bctr"] += 1
                elif xo == 16 and (w & 1): stats["blrl"] += 1
            elif op == 16:
                stats["bcond"] += 1
    # pass 2a: switch tables that find_jump_tables misses (other code shapes), found from the code that
    # addresses them: a lis/addi in a function builds the address of a run of code pointers in data,
    # a bctr with no known table follows it in the same function, and every target lies in that function
    # (its region between two bl-target starts). Vtables fail the last test: their targets are functions.
    def data_word(a):
        for b, s in dol.data:
            if b <= a < b + len(s) - 3: return struct.unpack_from(">I", s, a - b)[0]
        return None
    bl_starts = sorted(seeds)                       # entry + bl targets at this point
    found = 0
    for base, sec in dol.text:
        for k in range(0, len(sec) - 3, 4):
            w = struct.unpack_from(">I", sec, k)[0]
            if (w >> 26) != 15 or ((w >> 16) & 31) != 0: continue
            reg, hi = (w >> 21) & 31, (w & 0xFFFF) << 16
            for jn in range(1, 7):
                if k + 4 * jn + 4 > len(sec): break
                v2 = struct.unpack_from(">I", sec, k + 4 * jn)[0]
                if (v2 >> 26) == 14 and ((v2 >> 16) & 31) == reg:
                    table = (hi + sx(v2 & 0xFFFF, 16)) & 0xFFFFFFFF
                    pc0 = base + k
                    i = bisect.bisect_right(bl_starts, pc0) - 1
                    rs = bl_starts[i] if i >= 0 else base
                    re = bl_starts[i + 1] if i + 1 < len(bl_starts) else base + len(sec)
                    first = data_word(table)
                    if first is None or not (rs <= first < re): break
                    bctr = None
                    for pc2 in range(pc0, min(re, pc0 + 0x400), 4):
                        if dol.word(pc2) == 0x4E800420 and pc2 not in jump_tables: bctr = pc2; break
                    if bctr is None: break
                    tg, a = [], table
                    while True:
                        t = data_word(a)
                        if t is None or not (rs <= t < re) or (t & 3): break
                        tg.append(t); a += 4
                    if len(tg) >= 2:
                        jump_tables[bctr] = (table, tg); found += 1
                    break
                if ((v2 >> 21) & 31) == reg and (v2 >> 26) not in (36, 37, 38, 44, 52, 54): break
    jt_words = set(t + 4 * i for t, tg in jump_tables.values() for i in range(len(tg)))
    jt_targets = set(a for _, tg in jump_tables.values() for a in tg)
    data_jt_sorted = []
    # pass 2: code pointers in data. A function start follows a terminator or zero padding.
    labels = set()
    for base, sec in dol.data:
        for k in range(0, len(sec) - 3, 4):
            p = struct.unpack_from(">I", sec, k)[0]
            if not dol.in_text(p) or p in seeds or (base + k) in jt_words or p in jt_targets:
                continue
            prev = dol.word(p - 4)
            if prev is None or prev == 0 or terminator(prev):
                # a real function start: padding before it, a prologue, or a leaf that returns (blr) before
                # any plain branch. Otherwise (e.g. a switch case right after a `b`) it is only an extra
                # entry of the function that contains it: "dataw" does not delimit functions
                seeds[p] = "data" if looks_like_start(p, prev) else "dataw"
            else:
                labels.add(p)
    # pass 2b: function pointers built in code (lis rX,hi ; addi/ori rY,rX,lo) that land on a function
    # boundary: callbacks registered at run time (VISetPostRetraceCallback(fn)...) are only seen this way
    for base, sec in dol.text:
        for k in range(0, len(sec) - 3, 4):
            w = struct.unpack_from(">I", sec, k)[0]
            if (w >> 26) != 15 or ((w >> 16) & 31) != 0: continue
            reg, hi = (w >> 21) & 31, (w & 0xFFFF) << 16
            for j in range(1, 7):
                if k + 4 * j + 4 > len(sec): break
                v2 = struct.unpack_from(">I", sec, k + 4 * j)[0]
                op2 = v2 >> 26
                if op2 in (14, 24) and ((v2 >> 16) & 31) == reg and op2 == 14 or (op2 == 24 and ((v2 >> 21) & 31) == reg):
                    p = (hi + (sx(v2 & 0xFFFF, 16) if op2 == 14 else (v2 & 0xFFFF))) & 0xFFFFFFFF
                    if dol.in_text(p) and p not in seeds and p not in jt_targets:
                        prev = dol.word(p - 4)
                        if prev is None or prev == 0 or terminator(prev): seeds[p] = "code"
                    break
                if ((v2 >> 21) & 31) == reg and op2 not in (36, 37, 38, 44, 52, 54): break   # register overwritten
    # pass 3: boundaries by control flow. Strong starts (entry, bl targets, pointers in data or code)
    # delimit regions; each function is explored from its start through its branches up to the next
    # strong start. A plain `b` is a tail call only to a strong start or out of the region. Weak starts
    # (gap fillers, tail targets) become functions only where no function covers them.
    def explore(start, limit, strong):
        # linear scan with a "reach": the function ends at the first terminator past every internal
        # branch target seen so far, or at `limit` (the next strong start). A plain `b` is a tail call
        # only to a strong start other than this one, or out of [start, limit).
        pc, reach, flags, out = start, start, set(), []
        inside = lambda t: start <= t and (limit is None or t < limit)
        while True:
            w = dol.word(pc)
            if w is None:
                flags.add("runs-off"); break
            op = w >> 26
            if pc in jump_tables:
                for t in jump_tables[pc][1]:
                    if inside(t) and t > reach: reach = t
            elif w == 0x4E800420 and data_jt_sorted:      # bctr with no table seen in code: data-side tables nearby
                k = bisect.bisect_right(data_jt_sorted, pc)
                while k < len(data_jt_sorted) and data_jt_sorted[k] < pc + 0x4000 and inside(data_jt_sorted[k]):
                    if data_jt_sorted[k] > reach: reach = data_jt_sorted[k]
                    k += 1
            if op == 16 and not (w & 1):
                t = (sx(w & 0xFFFC, 16) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                if inside(t):
                    if t > reach: reach = t
                else: flags.add("jump-out")
            elif op == 18 and not (w & 1):
                t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                if inside(t) and (t not in strong or t == start):
                    if t > reach: reach = t
                else:
                    flags.add("tail"); out.append(t)
            if terminator(w) and pc >= reach:
                pc += 4; break
            pc += 4
            if limit is not None and pc >= limit:
                flags.add("fallthrough"); break
        return pc - start, flags, out

    funcs = {}
    for _ in range(12):
        strong = {a: k for a, k in seeds.items() if k in ("entry", "bl", "data", "code")}
        weak = {a: k for a, k in seeds.items() if a not in strong}
        order = sorted(strong)
        funcs = {}
        tails = set()
        for i, start in enumerate(order):
            nxt = order[i + 1] if i + 1 < len(order) else None
            size, flags, out = explore(start, nxt, strong)
            funcs[start] = (size, strong[start], flags)
            tails.update(out)
        # weak starts and uncovered code, in address order, each limited by the next start of any kind
        starts = sorted(funcs)
        def covered(a):
            i = bisect.bisect_right(starts, a) - 1
            return i >= 0 and starts[i] <= a < starts[i] + funcs[starts[i]][0]
        cand = sorted(a for a in set(weak) | tails if dol.in_text(a) and a not in funcs and not covered(a) and a not in jt_targets)
        for base, sec in dol.text:
            idx = bisect.bisect_left(starts, base); a = base; end = base + len(sec)
            while a < end:
                if idx < len(starts) and starts[idx] <= a:
                    a = max(a, starts[idx] + funcs[starts[idx]][0]); idx += 1; continue
                w = struct.unpack_from(">I", sec, a - base)[0]
                if w != 0 and a not in jt_targets:
                    cand.append(a)
                    a = starts[idx] if idx < len(starts) else end
                else:
                    a += 4
        cand = sorted(set(cand))
        all_starts = sorted(set(starts) | set(cand))
        for a in cand:
            if covered(a) or a in funcs: continue
            j = bisect.bisect_right(all_starts, a)
            nxt = all_starts[j] if j < len(all_starts) else None
            size, flags, out = explore(a, nxt, strong)
            funcs[a] = (size, seeds.get(a, "tail" if a in tails else "gap"), flags)
            tails.update(out)
        # whatever non-zero code is still uncovered: each uncovered span starts a function (reached
        # only through a pointer we did not see); repeat until every non-zero word belongs to one
        while True:
            st = sorted(funcs)
            gaps = []
            for base, sec in dol.text:
                idx = bisect.bisect_left(st, base); a = base; end = base + len(sec)
                if idx > 0 and st[idx - 1] + funcs[st[idx - 1]][0] > a: a = st[idx - 1] + funcs[st[idx - 1]][0]
                while a < end:
                    if idx < len(st) and st[idx] <= a:
                        a = max(a, st[idx] + funcs[st[idx]][0]); idx += 1; continue
                    w = struct.unpack_from(">I", sec, a - base)[0]
                    if w != 0 and a not in jt_targets:
                        gaps.append(a)
                        a = st[idx] if idx < len(st) else end
                    else:
                        a += 4
            gaps = [g for g in gaps if g not in funcs]
            if not gaps: break
            bound = sorted(set(st) | set(gaps))
            for a in gaps:
                j = bisect.bisect_right(bound, a)
                nxt = bound[j] if j < len(bound) else None
                size, flags, out = explore(a, nxt, strong)
                funcs[a] = (max(size, 4), seeds.get(a, "gap"), flags)
                tails.update(out)
        # tail targets that are still uncovered need another round as functions of their own
        new = {t: "tail" for t in tails if dol.in_text(t) and t not in seeds}
        starts2 = sorted(funcs)
        def covered2(x):
            i = bisect.bisect_right(starts2, x) - 1
            return i >= 0 and starts2[i] <= x < starts2[i] + funcs[starts2[i]][0]
        new = {t: k for t, k in new.items() if not covered2(t) and t not in funcs}
        if not new:
            break
        seeds.update(new)
    # report
    kinds = {}
    for s, (size, kind, flags) in funcs.items():
        kinds[kind] = kinds.get(kind, 0) + 1
    total = sum(len(s) for _, s in dol.text)
    covered = sum(v[0] for v in funcs.values())
    sizes = sorted(v[0] for v in funcs.values())
    print(f"functions: {len(funcs):,}  by origin: " + ", ".join(f"{k} {v:,}" for k, v in sorted(kinds.items())))
    print(f"covered {covered:,} of {total:,} text bytes ({100.0 * covered / total:.2f}%)")
    print(f"sizes: median {sizes[len(sizes)//2]} bytes, 90% <= {sizes[int(len(sizes)*0.9)]}, largest {sizes[-1]:,}")
    print(f"fallthrough {sum('fallthrough' in v[2] for v in funcs.values()):,}, with tail calls {sum('tail' in v[2] for v in funcs.values()):,}")
    print(f"indirect: bctrl {stats['bctrl']:,} (virtual/callback calls), bctr {stats['bctr']:,} (switches + tail), blrl {stats['blrl']:,}")
    print(f"jump tables: {len(jump_tables):,} with {len(jt_targets):,} distinct case targets; other data words pointing mid-function: {len(labels):,}")
    starts_sorted = sorted(funcs)
    orphan = 0
    with open(outdir + "/jumptables.csv", "w") as f:
        f.write("bctr,table,targets\n")
        for pc in sorted(jump_tables):
            table, tg = jump_tables[pc]
            i = bisect.bisect_right(starts_sorted, pc) - 1
            fs = starts_sorted[i]; fe = fs + funcs[fs][0]
            if any(not (fs <= t < fe) for t in tg): orphan += 1
            f.write(f"{pc:08x},{table:08x},{' '.join(f'{t:08x}' for t in tg)}\n")
    print(f"jump tables with a case outside their function: {orphan:,}")
    labels |= jt_targets
    with open(outdir + "/functions.csv", "w") as f:
        f.write("start,size,origin,flags\n")
        for s in sorted(funcs):
            size, kind, flags = funcs[s]
            f.write(f"{s:08x},{size},{kind},{'|'.join(sorted(flags))}\n")
    with open(outdir + "/labels.csv", "w") as f:
        for a in sorted(labels):
            f.write(f"{a:08x}\n")
    # extra entry points: starts and data/code pointers that landed inside another function. The
    # translator gives each one an fn_ADDR that enters the owner's body at that label.
    st = sorted(funcs)
    def owner_of(a):
        i = bisect.bisect_right(st, a) - 1
        return st[i] if i >= 0 and st[i] < a < st[i] + funcs[st[i]][0] else None
    entries = {}
    for a in set(seeds) | labels:
        if a in funcs: continue
        o = owner_of(a)
        if o is not None: entries[a] = o
    # branches (b / bc) from one function into the middle of another: shared tails, overload stubs
    for s, (size, kind, flags) in funcs.items():
        for pc in range(s, s + size, 4):
            w = dol.word(pc)
            if w is None: continue
            op = w >> 26
            if op not in (16, 18): continue
            t = ((sx(w & 0xFFFC, 16) if op == 16 else sx(w & 0x03FFFFFC, 26)) + (0 if w & 2 else pc)) & 0xFFFFFFFF
            if s <= t < s + size or t in funcs: continue
            o = owner_of(t)
            if o is not None: entries[t] = o
    with open(outdir + "/entries.csv", "w") as f:
        f.write("entry,owner\n")
        for a in sorted(entries):
            f.write(f"{a:08x},{entries[a]:08x}\n")
    print(f"extra entry points inside functions: {len(entries):,}")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
