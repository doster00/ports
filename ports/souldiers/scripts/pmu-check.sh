#!/bin/bash
# port check do Souldiers GOG (Unity 2019.4.32f1 Mono), tag armv7 last-armhf
export PMUNITY_REPO=~/gk/pmu-armhf
export PMU_TPK=$(ls ~/gk/venv/lib/python*/site-packages/UnityPy/resources/lzma.tpk | head -1)
~/gk/target-pmu-lastarmhf/release/pmu port check ~/gk/souldiers-gog > /mnt/d/Projetos/ports/souldiers/experiments/port-check.txt 2>&1
echo "rc=$?"
