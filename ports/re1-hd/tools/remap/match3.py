# usage: match3.py sites.json gog.calls -> per group: candidates ranked by distance from the shift predicted by anchors
import sys, json, collections, bisect
sites = json.load(open(sys.argv[1]))
fc = collections.defaultdict(list)
for ln in open(sys.argv[2]):
    t = ln.split()
    if t[1] == "vt": fc[t[-1]].append((int(t[0], 16), int(t[2], 16), int(t[-2])))
anchors = [(0x7ba3b0, 0x763520), (0x8927b0, 0x85c4c0), (0x8a60e0, 0x8704b0), (0x9de120, 0x9c2f30), (0x9dea80, 0x9c3850),
           (0x9dfb50, 0x9c4780), (0xa05810, 0x9eb770), (0xa05ba0, 0x9ebac0)]
anchors.sort()
def shift(a):
    xs = [x for x, _ in anchors]; i = bisect.bisect_left(xs, a)
    lo = anchors[max(0, i - 1)]; hi = anchors[min(len(anchors) - 1, i)]
    if lo == hi: return lo[0] - lo[1]
    t = (a - lo[0]) / (hi[0] - lo[0])
    return (lo[0] - lo[1]) * (1 - t) + (hi[0] - hi[1]) * t
groups = collections.OrderedDict()
for s in sites:
    if s[5] is not None and s[2] and "?" not in s[2]: groups.setdefault(s[2], []).append(s)
def embeds(seq, calls):
    i = 0
    for _, off, _ in calls:
        if i < len(seq) and off == seq[i]: i += 1
    return i == len(seq)
for g, ss in groups.items():
    ss.sort(); seq = [s[5] for s in ss]; ga = int(g[2:], 16)
    pred = int(ga - shift(ga))
    c = [f for f, cl in fc.items() if embeds(seq, cl)]
    c.sort(key=lambda f: abs(int(f[2:], 16) - pred))
    print("%s pred=%x n=%d: %s" % (g, pred, len(seq), " ".join("%s(%d,%+x)" % (f, len(fc[f]), int(f[2:], 16) - int(pred)) for f in c[:4])))
