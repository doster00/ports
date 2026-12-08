#!/bin/bash
# pull.sh <rotulo>: traz capturas/telemetria do R36S e converte
cd D:/Projetos/ports/infernax; L=${1:?}; d=captures/r36s-20261206/$L; mkdir -p $d
scp -q "ark@${CONSOLE_IP}:infx/results/$L/shots/*.bgra" "ark@${CONSOLE_IP}:infx/results/$L/resources.log" "ark@${CONSOLE_IP}:infx/results/$L/build.txt" $d/
ssh ark@${CONSOLE_IP} "grep -E 'timing up to|fps at|longframe' ~/infx/results/$L/run.log" > $d/timing.log
for f in $d/*.bgra; do python -I scripts/bgra2png.py $f && rm -- "$f"; done
ssh ark@${CONSOLE_IP} "grep 'timing up to' ~/infx/results/$L/run.log" | sed -E 's/.*frame (time p50 [0-9.]+ \/ p95 [0-9.]+).*GPU ([^;]*).*/\1 GPU \2/' | tail -5
awk '{print $2,$3,$4,$5}' $d/resources.log 2>/dev/null | tail -2
