#!/bin/bash
# Gera ~/gk/okko/okko-6000.3.26.tpk (lzma.tpk do UnityPy + PlayerSettings 6000.3.26f1) e confere com o pmu do PC
source ~/gk/venv/bin/activate
T=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
python /mnt/d/Projetos/ports/okko/scripts/tpk_ps6000326.py "$T" ~/gk/okko/okko-6000.3.26.tpk || exit 1
cd ~/gk/okko/rehearse/roms/ports/okko
D=$(ls -d gamedata/game/*_Data | head -1); PL=$(ls -d gamedata/.setup*/player | head -1)
rm -rf /tmp/okad
PMU_TPK=$HOME/gk/okko/okko-6000.3.26.tpk ~/gk/target-pmu-host/release/pmu android-data --src "$D" --pkg "$PL" --mono64 \
  --out /tmp/okad --name x --package com.x --pack none --streaming-assets both 2>&1 | tail -8
ls /tmp/okad | head
