# usage: match4.py sites.json gog.calls out.json
# assign every vtable site of a Steam function group to a GOG call: best candidate function by (relative-offset cost), DP inside.
import sys, json, collections, bisect
sites = json.load(open(sys.argv[1]))
fc = collections.defaultdict(list)
for ln in open(sys.argv[2]):
    t = ln.split()
    if t[1] == "vt": fc[t[-1]].append((int(t[0], 16), int(t[2], 16), int(t[-2])))
anchors = sorted([(0x7ba3b0, 0x763520), (0x8927b0, 0x85c4c0), (0x8a60e0, 0x8704b0), (0x9de120, 0x9c2f30), (0x9dea80, 0x9c3850),
           (0x9dfb50, 0x9c4780), (0xa05810, 0x9eb770), (0xa05ba0, 0x9ebac0)])
def shift(a):
    xs = [x for x, _ in anchors]; i = bisect.bisect_left(xs, a)
    lo = anchors[max(0, i - 1)]; hi = anchors[min(len(anchors) - 1, i)]
    if lo == hi: return lo[0] - lo[1]
    t = (a - lo[0]) / (hi[0] - lo[0]); return (lo[0] - lo[1]) * (1 - t) + (hi[0] - hi[1]) * t
groups = collections.OrderedDict()
for s in sites:
    if s[5] is not None and s[2] and "?" not in s[2]: groups.setdefault(s[2], []).append(s)
INF = 10**9
def assign(ss, gf, ga):
    calls = fc[gf]; n, m = len(ss), len(calls)
    ga_i = int(gf[2:], 16)
    # dp[i][j]: min cost assigning first i sites using calls up to j (site i-1 -> call j-1)
    best = [[INF] * (m + 1) for _ in range(n + 1)]; back = {}
    best[0] = [0] * (m + 1)
    for i in range(1, n + 1):
        s = ss[i - 1]; rel = s[0] - ga
        for j in range(1, m + 1):
            best[i][j] = best[i][j - 1]; back[(i, j)] = (i, j - 1)
            ca, off, sz = calls[j - 1]
            if off == s[5] and best[i - 1][j - 1] < INF:
                c = best[i - 1][j - 1] + abs((ca - ga_i) - rel)
                if c < best[i][j]: best[i][j] = c; back[(i, j)] = (i - 1, j - 1, True)
    if best[n][m] >= INF: return None
    out = []; i, j = n, m
    while i > 0:
        b = back[(i, j)]
        if len(b) == 3: out.append((i - 1, j - 1)); 
        i, j = b[0], b[1]
    out.reverse()
    return best[n][m], [(ss[a], calls[b]) for a, b in out]
res = {}
for g, ss in groups.items():
    ss.sort(); ga = int(g[2:], 16); pred = int(ga - shift(ga))
    seq = [s[5] for s in ss]
    cands = []
    for f in fc:
        fa = int(f[2:], 16)
        if abs(fa - pred) > 0x3000: continue
        r = assign(ss, f, ga)
        if r: cands.append((r[0] + abs(fa - pred) // 16, f, r))
    cands.sort(key=lambda x: x[0])
    print("== %s (steam n=%d) pred=%x" % (g, len(ss), pred))
    for k, (c, f, r) in enumerate(cands[:3]):
        print("   %s cost=%d  %s" % (f, c, " ".join("%x>%x(%+d)" % (a[0], b[0], (b[0] - int(f[2:], 16)) - (a[0] - ga)) for a, b in r[1])))
    res[g] = [(c, f, [(a[0], b[0]) for a, b in r[1]]) for c, f, r in cands[:3]]
json.dump(res, open(sys.argv[3], "w"))
