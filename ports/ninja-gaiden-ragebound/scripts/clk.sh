#!/bin/bash
# Fase H: rodada longa na fase 1 com clocks/variáveis. Uso: clk.sh <tag> "<VAR=x ...>" [segundos=480]
# Espera esfriar (<= COOL mC) com o ES ligado, preserva saves, injeta até a fase, traz log e resumo térmico.
IP=${IP:-IP-DO-CONSOLE}; E=/d/Projetos/ports/ninjagaiden; TAG=$1; G=/roms/ports/ninjagaiden; SECS=${3:-480}; COOL=${COOL:-60000}
ssh -n ark@$IP "pgrep -x ng-nx >/dev/null && exit 9; for i in \$(seq 120); do t=\$(cat /sys/class/thermal/thermal_zone0/temp); [ \$t -le $COOL ] && break; sleep 5; done; echo inicio_temp=\$(cat /sys/class/thermal/thermal_zone0/temp); rm -rf $G/saves.perf; cp -r $G/saves $G/saves.perf" || exit 1
RUN_ENV="BC_DIAG=0 BC_SHADER_DUMP=0 BC_CAPTURE_FIRST=1 ${2:-}" CAP_EVERY=${CAP_EVERY:-100000} bash $E/scripts/run.sh $TAG 0 $SECS "60:b 70:b 80:b 90:b 100:b 110:b 125:b 140:b 160:b" >/dev/null 2>&1
ssh -n ark@$IP "rm -rf $G/saves; cp -r $G/saves.perf $G/saves; amixer -q sset Master 0%"
python -I $E/scripts/clksum.py $E/runs/$TAG/test-$TAG.log $E/runs/$TAG/rss-$TAG.log
