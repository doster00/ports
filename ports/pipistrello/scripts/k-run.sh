#!/bin/bash
# Uso: k-run.sh <tag> [segundos=1050]  — título → New Game → história → andar; dump de shader ligado; volume 0
TAG=$1; S=${2:-1050}
INJ=""; for t in $(seq 300 10 540); do INJ="$INJ $t:b"; done
for t in $(seq 545 12 800); do INJ="$INJ $t:b"; done
for t in $(seq 810 24 $((S-30))); do INJ="$INJ $t:right/4 $((t+6)):up/3 $((t+10)):left/4 $((t+16)):down/3 $((t+20)):y"; done
BC_DIAG=0 DUMP=1 FLOOR=0 CAP_EVERY=${CAP_EVERY:-900} INJECT="$INJ" bash /d/Projetos/ports/pipistrello/scripts/forcetest.sh $TAG none x $S 2>&1 | grep -E "STOP|PORT_EXIT|RSS"
ssh -n ark@IP-DO-CONSOLE "cd /roms/ports/pipistrello; R=\$(grep -oE 'run_id=[0-9]+' reports/test-$TAG.log | cut -d= -f2); ls data | grep -E \"nvn-zero-shader-.*-\$R-\"; echo RID=\$R; ls -A saves; ls --full-time data/nvn-frame-ppm-\$R-* | awk '{print \$7,\$9}' | sort"
