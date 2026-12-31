#!/bin/bash
# pc.sh <segundos> [VAR=val ...]   roda no PC sem video e sem placa de som; saida em ~/hp1/run.log
G=~/hp1; T=$1; shift; mkdir -p $G/hdd
env HP_NULL=1 HP_AUDIO=0 HP_SECS=$T SDL_VIDEODRIVER=dummy "$@" timeout -k 5 $((T+20)) $G/build-pc/hp1 $G/assets $G/hdd > $G/run.log 2>&1; echo "rc=$?"
wc -l $G/run.log; ls -t $G/build-pc/logs 2>/dev/null | head -3
