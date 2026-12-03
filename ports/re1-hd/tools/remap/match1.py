# usage: match1.py patches.txt slots.h gog.calls  -> candidate GOG functions per Steam function group
import sys, re, collections
pt, slots, calls = sys.argv[1:4]
tabs = {}
for m in re.finditer(r"rn_slots_(\w+)_m\[\] = \{(.*?)\};", open(slots).read()):
    tabs[m.group(1)] = [n for n, _ in re.findall(r'\{"(\w+)", (\d+)\}', m.group(2))]
iface = {"Direct3D9": "d3d9", "9": "d3d9", "Device9": "device", "Texture9": "texture", "CubeTexture9": "cube", "VolumeTexture9": "volume_tex",
         "Surface9": "surface", "VertexBuffer9": "vbuffer", "IndexBuffer9": "ibuffer", "Query9": "query", "PixelShader9": "shader", "VertexShader9": "shader"}
sites = []   # addr, native, func, iface, method, off
for ln in open(pt):
    ln = ln.rstrip("\n")
    m = re.match(r"([0-9a-f]+) @call (\w+)\s*#\s*(.*)", ln)
    if not m: continue
    a, nat, cm = int(m.group(1), 16), m.group(2), m.group(3)
    mm = re.match(r"(F_[0-9a-f?]+ )?(?:\(?[\w ]*\)?\s*)?(\w+)::(\w+)", cm)
    fn = re.match(r"(F_[0-9a-f?]+)", cm)
    fn = fn.group(1) if fn else None
    im = re.search(r"(\w+)::(\w+)", cm)
    if im and im.group(1) in iface:
        t = iface[im.group(1)]; meth = im.group(2)
        off = 4 * tabs[t].index(meth) if meth in tabs[t] else None
    else: t = meth = off = None
    sites.append((a, nat, fn, t, meth, off, cm))
import json
json.dump(sites, open(sys.argv[4], "w"))
for s in sites: print("%x %-26s %-10s %-9s %-18s %s" % (s[0], s[1], s[2], s[3], s[4], None if s[5] is None else hex(s[5])))
