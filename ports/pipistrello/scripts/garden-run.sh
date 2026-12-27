#!/bin/bash
# garden-run.sh <tag> [LIVE_ENV]: inicia, vai ao jardim (save File 1), captura <tag>-g.png e mede fps 12 s.
cd /d/Projetos/ports/pipistrello
IP=IP-DO-CONSOLE
ssh -n ark@$IP "pkill -x terminator2d-ne; sleep 5"; sleep 3
LIVE_ENV="$2" bash scripts/live.sh start $1 900
# espera o título (log com BC_PRESENT_DRAWS frame >= 1700 = fim do carregamento aprox.)
for i in $(seq 1 60); do sleep 5; f=$(ssh -n ark@$IP "grep -a 'BC_PRESENT_DRAWS frame=' /roms/ports/pipistrello/reports/test-$1.log | tail -1 | sed 's/.*frame=\([0-9]*\).*/\1/'"); [ "${f:-0}" -ge 2600 ] && break; done
for k in 1 2 3 4; do bash scripts/live.sh press "0:b" >/dev/null; sleep 8; done
sleep 12
bash scripts/live.sh shot $1-g
bash scripts/live.sh fps 12 | head -1
