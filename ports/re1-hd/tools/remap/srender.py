# usage: srender.py gog.lst : find the global holding the sRender instance: "mov r, [G]" followed within 6 insns by [r+0x33df0|0x433e08|0x433e10|0x447ddc]
import sys, re, collections
L = [l.rstrip() for l in open(sys.argv[1])]
hit = collections.Counter()
pat = re.compile(r"mov (e..), dword ptr \[0x([0-9a-f]+)\]$")
for i, l in enumerate(L):
    m = pat.search(l.split(": ", 1)[1]) if ": " in l else None
    if not m: continue
    r, g = m.group(1), m.group(2)
    for k in range(i + 1, min(i + 7, len(L))):
        if re.search(r"\[%s(?: \+ \w+\*\d)? \+ 0x(33df0|433e08|433e10|447ddc|433e80|447dd8)\]" % r, L[k]): hit[g] += 1; break
for g, n in hit.most_common(8): print(g, n)
