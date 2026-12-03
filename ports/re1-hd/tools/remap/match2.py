# usage: match2.py sites.json gog.calls  -> for each Steam function group list GOG functions that embed its ordered vtable-offset sequence
import sys, json, collections
sites = json.load(open(sys.argv[1]))
fc = collections.defaultdict(list)   # gog fn -> [(addr, off, size)]
for ln in open(sys.argv[2]):
    t = ln.split(); a, k, v = t[0], t[1], t[2]; sz = t[-2]; f = t[-1]
    if k == "vt": fc[f].append((int(a, 16), int(v, 16), int(sz)))
groups = collections.OrderedDict()
for s in sites:
    if s[5] is not None and s[2]: groups.setdefault(s[2], []).append(s)
def embeds(seq, calls):
    i = 0
    for _, off, _ in calls:
        if i < len(seq) and off == seq[i]: i += 1
    return i == len(seq)
for g, ss in groups.items():
    ss.sort()
    seq = [s[5] for s in ss]
    c = [f for f, cl in fc.items() if embeds(seq, cl)]
    # prefer small functions (fewest vt calls)
    c.sort(key=lambda f: len(fc[f]))
    print("%s n=%d seq=%s -> %d cands: %s" % (g, len(seq), " ".join("%x" % x for x in seq), len(c), " ".join("%s(%d)" % (f, len(fc[f])) for f in c[:6])))
