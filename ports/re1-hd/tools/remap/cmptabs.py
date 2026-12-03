# usage: cmptabs.py gog.lst exe (cwd RE1-Remake-Recomp): tables addressed [r*4 + C] whose first 8 dwords are a permutation of D3DCMP 1..8
import sys, re, struct
sys.path.insert(0, "framework/win32/tools")
import pe32
pe = pe32.PE32(sys.argv[2])
seen = {}
for ln in open(sys.argv[1]):
    for m in re.finditer(r"\[(?:e..\*4|e.. \+ e..\*4) \+ 0x([0-9a-f]{6,7})\]", ln):
        a = int(m.group(1), 16)
        seen.setdefault(a, ln.split(":")[0])
for a in sorted(seen):
    try: d = pe.read(a, 32)
    except Exception: continue
    if len(d) < 32: continue
    v = struct.unpack("<8I", d)
    if sorted(v) == list(range(1, 9)): print("%x %s first use %s" % (a, v, seen[a]))
