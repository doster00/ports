#!/bin/bash
# experimento de desempenho na cena da biblioteca: EXTRA="VAR=x ..." bash exp.sh
# resume: fps (media dos ultimos 4), GPU media, passes/quadro, temperatura
L=/roms/ports/seaofstars/launch.log
TOTAL=${TOTAL:-250} HOOK=/home/ark/measure.sh EXTRA="SOS_VK_PASSLOG=1 $EXTRA" bash /home/ark/go-game.sh > /tmp/exp.out 2>&1
grep -E '^temp|saiu' /tmp/exp.out
echo "fps: $(grep 'st/fps' $L | tail -4 | awk '{s+=$2} END {printf "%.1f", s/NR}')  gpu: $(grep -o 'gpu_load=[0-9]*' /tmp/exp.out | cut -d= -f2 | awk '{s+=$1} END {printf "%.0f%%", s/NR}')  cpu: $(grep -o 'cpu=[0-9]*' /tmp/exp.out | tail -1)  temp_fim: $(cat /sys/class/thermal/thermal_zone0/temp)"
grep 'sos/pass' $L | tail -1 | awk '{n=0; for(i=1;i<=NF;i++) if($i ~ /^[0-9]+x[0-9]+:/){split($i,a,":"); n+=a[2]}; f=$(NF>0?6:0); print}' | sed 's/\[sos\/pass\] //'
grep -E 'sos/set|sos/feat\].*(EXCECAO)' $L | grep -v 'dump\|instancia\|set inst' | awk '!s[$0]++' | head -20
