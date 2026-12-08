#!/bin/sh
# Valida o port gerado e empacota (rodar no WSL): sh /mnt/d/Projetos/ports/ballxpit/scripts/check-port.sh
set -u
P="/mnt/d/Projetos/ports/ballxpit/BALL x PIT/port"
PG=/mnt/d/Projetos/ports/portgen/portgen.py
OUT=/mnt/d/Projetos/ports/ballxpit/dist/ballxpit-port.zip
cd "$P" || exit 1
for f in "BALL x PIT.sh" ballxpit/*.sh; do bash -n "$f" && echo "bash -n ok: $f"; done
python3 -I -m py_compile ballxpit/setup.py ballxpit/backup-saves.py ballxpit/memory-watch.py && echo "py ok"
file ballxpit/unity6-gles3 ballxpit/libdtr-adapter.so
sha256sum ballxpit/unity6-gles3 ballxpit/libdtr-adapter.so
python3 -I "$PG" check "$P"
rm -f "$OUT"
python3 -I "$PG" pack "$P" "$OUT"
echo "pack rc=$?"
python3 -I - "$OUT" <<'EOF'
import sys, zipfile, hashlib
z = zipfile.ZipFile(sys.argv[1])
names = z.namelist()
bad = [n for n in names if n.lower().endswith(('.apk', '.obb', '.dat', '.bank', '.bundle')) or
       any(x in n for x in ('libil2cpp', 'libunity.so', 'libfmod', 'libmain.so', 'global-metadata', 'apkvision'))]
print('arquivos:', len(names), 'testzip:', z.testzip(), 'suspeitos:', bad)
print('sha256:', hashlib.sha256(open(sys.argv[1], 'rb').read()).hexdigest())
EOF
