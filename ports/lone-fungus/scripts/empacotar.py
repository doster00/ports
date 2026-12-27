#!/usr/bin/env python3
"""Gera build/pacote/lonefungus-<versão>.zip e o zip do código. Só entra o que está nas listas; dado do jogo aborta."""
import sys, zipfile, hashlib
from pathlib import Path
R = Path(__file__).resolve().parent.parent; V = sys.argv[1] if len(sys.argv) > 1 else "test01"
O = R / "build/pacote"; O.mkdir(parents=True, exist_ok=True)
(R / "dist/lonefungus/bin/lonefungus-nx").write_bytes((R / "build/bin/lonefungus-nx").read_bytes())
PORT = [R / "dist/LoneFungus.sh", *(p for p in (R / "dist/lonefungus").rglob("*") if p.is_file())]
RASC = {"q.sh", "passo.sh", "fase.sh"}
SRC = [p for d in ("src", "scripts", "dist/test") for p in (R / d).rglob("*") if p.is_file() and "__pycache__" not in p.parts and p.name not in RASC]
BAD = {".seg", ".section", ".glsl", ".frag", ".vert", ".dat", ".nsp", ".nsz", ".nca", ".nso", ".keys", ".png", ".sav"}
def z(name, files, base):
    for p in files:
        if p.suffix.lower() in BAD or p.name in ("main", "sdk", "rtld", "subsdk0") or p.stat().st_size > 8 << 20: sys.exit(f"dado do jogo? {p}")
    f = O / name
    with zipfile.ZipFile(f, "w", zipfile.ZIP_DEFLATED) as a:
        for p in sorted(files): a.write(p, p.relative_to(base).as_posix())
    print(name, len(files), f.stat().st_size, hashlib.sha256(f.read_bytes()).hexdigest()[:16])
z(f"lonefungus-{V}.zip", PORT, R / "dist"); z(f"lonefungus-{V}-source.zip", SRC, R)
