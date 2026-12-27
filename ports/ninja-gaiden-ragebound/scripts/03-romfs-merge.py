# RomFS mesclado (update v393216 BKTR sobre a base v0) com hactool --basenca, extraído para pasta
# (o hactool 1.4 não grava --romfs=arquivo em seção Patch RomFS). Imagem depois com mkromfs.py.
# Chaves num HOME temporário (scratchpad); nada é impresso. Uso: python -I 03-romfs-merge.py <hactool> <hk.keys> <gk-t2> <tmp>
import os, shutil, subprocess, sys
from pathlib import Path
H, K, W, T = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4])
sw = T / ".switch"; sw.mkdir(parents=True, exist_ok=True)
shutil.copy(K, sw / "prod.keys")
lines = []
for d in ("nca-base", "nca-upd"):
    t = next((W / d).glob("*.tik")).read_bytes()
    lines.append(f"{t[0x2a0:0x2b0].hex()} = {t[0x180:0x190].hex()}\n")
(sw / "title.keys").write_text("".join(lines), newline="\n")
prog = lambda d: max((p for p in (W / d).glob("*.nca") if "cnmt" not in p.name), key=lambda p: p.stat().st_size)
env = dict(os.environ, HOME=str(T), USERPROFILE=str(T))
r = subprocess.run([H, f"--basenca={prog('nca-base')}", f"--romfsdir={W/'romfs'}", str(prog("nca-upd"))],
                   capture_output=True, text=True, errors="replace", env=env)
for l in (r.stdout + r.stderr).splitlines():
    if any(w in l for w in ("Saving", "Done", "ail", "rror", "nvalid", "BKTR", "Patch")) and "itlekey" not in l and "value" not in l: print(l)
print("exit", r.returncode)
shutil.rmtree(sw)
