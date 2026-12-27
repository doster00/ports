# Extrai RomFS base (cru), ExeFS do update e RomFS mesclado (BKTR) com hactool 1.4. Não imprime chaves.
# Uso (Windows): python -I 02-extract.py <hactool.exe> <hk.keys> <dir gk-t2 (UNC ou local)>
import subprocess, sys
from pathlib import Path
H, K, W = sys.argv[1], sys.argv[2], Path(sys.argv[3])
def tkey(d): return next(d.glob("*.tik")).read_bytes()[0x180:0x190].hex()
def prog(d): return max((p for p in d.glob("*.nca") if "cnmt" not in p.name), key=lambda p: p.stat().st_size)
def run(args):
    r = subprocess.run([H, "-k", K] + args, capture_output=True, text=True, errors="replace")
    for l in (r.stdout + r.stderr).splitlines():
        if "value" not in l and "Key (" not in l and "key" not in l.lower(): print("  ", l)
    print("exit", r.returncode)
b, u = W / "nca-base", W / "nca-upd"
print("base", prog(b).name, "upd", prog(u).name)
if not (W / "romfs-base.img").exists():
    run([f"--titlekey={tkey(b)}", f"--romfs={W/'romfs-base.img'}", f"--exefsdir={W/'exefs-base'}", str(prog(b))])
# RomFS mesclado: o hactool 1.4 falha ("directory cache") com --baseromfs do nível final; o RomFS vem dos 623
# arquivos já conferidos (mkromfs). Aqui só o ExeFS do update (romfs falso, descartado).
run([f"--titlekey={tkey(u)}", "--basefake", f"--exefsdir={W/'exefs'}", str(prog(u))])
