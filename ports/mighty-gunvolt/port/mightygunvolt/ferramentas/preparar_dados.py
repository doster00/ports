#!/usr/bin/env python3
"""Prepara os dados do Mighty Gunvolt 2.1.0 (Switch) a partir da cópia do usuário. Autor: doster00.
Uso: preparar_dados.py <pasta ExeFS> <pasta RomFS> <pasta data do port>"""
import hashlib, shutil, subprocess, sys, tempfile
from pathlib import Path
MAIN = "@MAIN@"
if len(sys.argv) != 4: raise SystemExit(__doc__)
exefs, romfs, out = map(Path, sys.argv[1:]); here = Path(__file__).resolve().parent
if not (exefs / "main").is_file() or not romfs.is_dir(): raise SystemExit("ExeFS ou RomFS não encontrados.")
if hashlib.sha256((exefs / "main").read_bytes()).hexdigest() != MAIN:
    raise SystemExit("O 'main' não é o original da versão 2.1.0. Este port só aceita a cópia original, sem alteração.")
out.mkdir(parents=True, exist_ok=True); part = out / "romfs.section.part"
subprocess.run([sys.executable, str(here / "mkromfs.py"), str(romfs), str(part)], check=True)
with tempfile.TemporaryDirectory() as t:
    subprocess.run([sys.executable, str(here / "prepare.py"), str(exefs), str(part), t], check=True)
    for f in Path(t).glob("*.seg"): shutil.copyfile(f, out / f.name)
part.replace(out / "romfs.section"); print("Pronto:", out)
