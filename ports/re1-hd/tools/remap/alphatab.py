# usage: alphatab.py gog.lst exe : candidates for the alpha-func table (Steam 0xc853a8): a "shr r, 3" + "and r, 0xff" then [r*4 + C]
import sys, re, struct
L = [l.rstrip() for l in open(sys.argv[1])]
raw = open(sys.argv[2], "rb").read()
cand = {}
for i, l in enumerate(L):
    if not re.search(r": shr e.., 3$", l): continue
    reg = re.search(r"shr (e..), 3", l).group(1)
    for k in range(i + 1, min(i + 5, len(L))):
        m = re.search(r"\[%s \**4 \+ 0x([0-9a-f]+)\]" % reg, L[k])
        if m: cand.setdefault(m.group(1), []).append((l.split(":")[0], L[k].split(":")[0])); 
for a, v in cand.items():
    print(a, v[:3])
