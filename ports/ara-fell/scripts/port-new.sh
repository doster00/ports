#!/bin/bash
export PMUNITY_REPO=~/gk/pmu-armhf PMU_TPK=$(find ~/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
mkdir -p ~/gk/ports/arafell-src; cd ~/gk/ports/arafell-src
~/gk/target-pmu-lastarmhf/release/pmu port new arafell --data ~/gk/arafell/game; echo "rc=$?"
ls -la arafell; cat arafell/port.toml; cat arafell/*.sh
grep -n -i "galaxy\|gog" -r $PMUNITY_REPO/docs/*.md | cut -c1-300 | head -20
