#!/bin/bash
export PMUNITY_REPO=$HOME/gk/pmu-armhf
export PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
$HOME/gk/target-pmu-lastarmhf/release/pmu port check $HOME/fox/gog/data/noarch/game 2>&1 | tee /mnt/d/Projetos/ports/foxnforests/experiments/port-check-gog.txt
