"""gotname.py <ExeFS> <modulo> <got_off...> : nome do símbolo da relocação (JUMP_SLOT/GLOB_DAT/ABS64) em cada endereço do módulo."""
import sys, struct, importlib.util
spec = importlib.util.spec_from_file_location("p", "/mnt/d/Projetos/ports/zenonia/src/zn-nx/prepare-bc.py")
p = importlib.util.module_from_spec(spec); spec.loader.exec_module(p)
from pathlib import Path
ex, mod = Path(sys.argv[1]), sys.argv[2]
info = p.swpkg.parse_nso(ex / mod); segs = info["_segments"]
img = bytearray(segs["text"]); 
def place(seg):
    s = info["segments"][seg]; off = s.get("mem_offset", s.get("mem", s.get("offset")))
    return off
mem = {}
for k in ("text", "ro", "data"):
    s = info["segments"][k]
    off = next(s[x] for x in ("mem_off", "mem_offset", "mem") if x in s)
    mem[k] = off
size = mem["data"] + len(segs["data"])
img = bytearray(size)
for k in ("text", "ro", "data"): img[mem[k]:mem[k]+len(segs[k])] = segs[k]
mod0 = struct.unpack_from("<I", img, 4)[0]
dyn = mod0 + struct.unpack_from("<i", img, mod0 + 4)[0]
d = {}
i = dyn
while True:
    tag, val = struct.unpack_from("<qQ", img, i); i += 16
    if tag == 0: break
    d.setdefault(tag, val)
strtab, symtab = d[5], d[6]
def symname(idx):
    st_name = struct.unpack_from("<I", img, symtab + idx * 24)[0]
    e = img.index(b"\0", strtab + st_name); return img[strtab + st_name:e].decode()
rel = {}
for (a, s) in ((d.get(7), d.get(8)), (d.get(23), d.get(2))):
    if not a: continue
    for j in range(0, s, 24):
        off, inf, add = struct.unpack_from("<QQq", img, a + j)
        if inf >> 32: rel[off] = symname(inf >> 32)
        elif (inf & 0xffffffff) == 1027: rel[off] = f'RELATIVE -> {add:#x}'
for g in sys.argv[3:]:
    print(g, rel.get(int(g, 16), "?"))
