#!/bin/bash
# Reproduz no PC o passo android-data do setup (falhou com "read_str out of bounds" no ensaio de 15/12/2026)
cd ~/gk/okko/rehearse/roms/ports/okko
D=$(ls -d gamedata/game/*_Data 2>/dev/null | head -1)
echo "D=$D ($(ls "$D" | wc -l) arquivos)"
PL=$(ls -d gamedata/.setup*/player | head -1)
rm -rf /tmp/okad
source ~/gk/venv/bin/activate; export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
PMU_ADATA_TRACE=1 RUST_BACKTRACE=1 ~/gk/target-pmu-host/release/pmu android-data --src "$D" --pkg "$PL" --mono64 --out /tmp/okad \
  --name x --package com.x --pack none --streaming-assets both 2>&1 | tail -20
