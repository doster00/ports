#!/bin/bash
export PMUNITY_REPO=~/gk/pmu-armhf PMU_TPK=$(find ~/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
mkdir -p ~/gk/ports/souldiers-src; cd ~/gk/ports/souldiers-src
~/gk/target-pmu-lastarmhf/release/pmu port new souldiers --data ~/gk/souldiers-gog; echo "rc=$?"
ls -la souldiers; cat souldiers/port.toml
