#!/bin/bash
cd ~/gk/dredge/port/dredge
export PMUNITY_REPO=$HOME/gk/pmu-main PMUNITY=$HOME/gk/pmu-main PMU_DIR=$HOME/gk/pmu-main/tools/port/out/pmu
~/gk/target-pmu-host/release/pmu port new dredge --data ~/gk/dredge/in/dredge.apk --out ~/gk/dredge/port/dredge > /dev/null 2>&1; echo regen=$?
start=$(date +%s)
bash package.sh 2>&1 | tail -20
echo "pkg $(( $(date +%s)-start ))s"
ls -la out/
unzip -l out/*.zip | tail -40
mkdir -p /mnt/d/Projetos/ports/dredge/dist && cp out/*.zip /mnt/d/Projetos/ports/dredge/dist/
