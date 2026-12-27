#!/bin/bash
# Fase 1: clone LF em ext4, referências fixadas, deps Python, cópia do jogo.
set -euo pipefail
SRC=/mnt/d/Projetos/ports/psychonauts/upstream/Psychonauts-nx
W=$HOME/work/psychonauts-nx
STEAM="/mnt/c/Program Files (x86)/Steam/steamapps/common/Psychonauts"
if [ ! -d "$W/.git" ]; then
  git -c core.autocrlf=false clone --quiet "$SRC" "$W"
fi
cd "$W"; git config core.autocrlf false
git log --oneline -1
file tools/play.py
mkdir -p references build/tmp
python3 - <<'PY'
import json,subprocess,os
p=json.load(open('manifests/setup/pins.json'))
for r in p['references']:
    d='references/'+r['name']
    if not os.path.isdir(d):
        subprocess.run(['git','clone','--quiet',r['url'],d],check=True)
    subprocess.run(['git','-C',d,'checkout','--quiet',r['commit']],check=True)
    print(r['name'],subprocess.run(['git','-C',d,'rev-parse','HEAD'],capture_output=True,text=True).stdout.strip())
PY
python3 -m pip install --quiet --target build/recomp-deps -r requirements-recomp.txt --break-system-packages 2>&1 | tail -3
PYTHONPATH=.:build/recomp-deps python3 -c "import capstone,unicorn,pefile;print('deps ok',capstone.__version__,unicorn.__version__)"
if [ ! -f game/Psychonauts.exe ]; then
  mkdir -p game; time cp -a "$STEAM/." game/
fi
sha256sum game/Psychonauts.exe
du -sh game
