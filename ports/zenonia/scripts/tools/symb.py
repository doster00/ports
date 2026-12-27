"""symb.py <ExeFS> <modulo> <off1> [off2...] : símbolo exportado mais próximo (abaixo) de cada offset do .text."""
import sys, bisect, importlib.util
spec = importlib.util.spec_from_file_location("p", "/mnt/d/Projetos/ports/zenonia/src/zn-nx/prepare-bc.py")
p = importlib.util.module_from_spec(spec); spec.loader.exec_module(p)
from pathlib import Path
ex, mod = Path(sys.argv[1]), sys.argv[2]
info = p.swpkg.parse_nso(ex / mod); segs = info["_segments"]; syms = p.dynsym(info, segs["ro"])
tab = sorted((v[0], k, v[1]) for k, v in syms.items() if v[0] and v[0] < len(segs["text"]))
addrs = [t[0] for t in tab]
for o in sys.argv[3:]:
    off = int(o, 16); i = bisect.bisect_right(addrs, off) - 1
    a, n, sz = tab[i] if i >= 0 else (0, "?", 0)
    print(f"{off:#09x}  {n}+{off-a:#x}  (size {sz:#x}{' DENTRO' if off-a < sz else ' fora'})")
