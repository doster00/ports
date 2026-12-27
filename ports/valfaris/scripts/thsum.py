#!/usr/bin/env python3
"""thsum.py vf-ths.txt log.txt [offset]: CPU (ticks de 10 ms) e estados por thread em cada [hitch] do log."""
import re, sys, collections
ths, logf = sys.argv[1], sys.argv[2]
off = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0
rows = collections.defaultdict(list)  # tid -> [(t, name, state, cpu, wchan)]
start = None; S = []
for line in open(ths):
    p = line.split()
    if p[0] == "S":
        S.append((float(p[1]), p[2:])); continue
    t = float(p[0]); body = line.split(None, 1)[1]
    pre, rest0 = body.split(" (", 1); pre = pre.split()
    wchan, tid = (pre[0], pre[1]) if len(pre) == 2 else ("-", pre[0])
    name, rest1 = rest0.split(") ", 1); st, *rest = rest1.split()
    cpu = int(rest[10]) + int(rest[11]); start = int(rest[18]) / 100.0
    rows[tid].append((t, name, st, cpu, wchan))
hits = [(float(a), float(b)) for a, b in re.findall(r"^\[hitch\] ([\d.]+) ms at ([\d.]+) s", open(logf, errors="replace").read(), re.M)]
print("processo iniciou em", start, "uptime; amostras", S[0][0], "a", S[-1][0])
def window(t0, t1):
    out = []
    for tid, r in rows.items():
        seg = [x for x in r if t0 <= x[0] <= t1]
        if len(seg) < 2: continue
        d = seg[-1][3] - seg[0][3]
        sts = collections.Counter(x[2] for x in seg); w = collections.Counter(x[4] for x in seg)
        out.append((d, tid, seg[0][1], dict(sts), w.most_common(2)))
    return sorted(out, reverse=True)
for ms, at in hits:
    t1 = start + at + off; t0 = t1 - ms / 1000
    if ms < 300 or t0 < S[0][0] or t1 > S[-1][0]: continue
    print(f"\n== hitch {ms:.0f} ms at {at} s  (uptime {t0:.2f}-{t1:.2f}) ==")
    for d, tid, name, sts, w in window(t0, t1)[:7]:
        print(f"  {d:4d} ticks  {tid} {name:16s} {sts} {w}")
# referencia: janela calma de 1 s
