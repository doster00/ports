#!/bin/bash
# Reescreve main e sdk da 1.0.10 para o alvo android (x18) com o perfil 010020D01AD24000 e empacota com o dmhost (dados do jogo: não distribuir).
set -e
cd ~/sw/droidplay-core
PY=~/sw/venv-dm/bin/python
G=/mnt/d/Projetos/ports/animal-well/gamedata/switch/v655360
P=~/sw/aw-patched; rm -rf $P; mkdir -p $P
for m in main sdk; do
  echo "== $m"; DM_TARGET=android DM_GAME=010020D01AD24000 $PY dm/tools/patch_nso.py $G/ExeFS/$m $P $m 2>&1 | grep -v 'skipped:' | tail -6
done
ls -la $P | head -40
PK=~/sw/aw-pkg; rm -rf $PK; mkdir -p $PK
cp ~/sw/dmprobe2/dmhost $PK/; cp -r $P $PK/patched
tar -C $PK -czf ~/sw/aw-pkg.tgz . && ls -la ~/sw/aw-pkg.tgz
