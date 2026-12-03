#!/bin/bash
# RG43H: roda o Animal Well (Switch 1.0.10) no dmhost com backend null, sem janela, por $1 s (padrão 90); RSS a cada 5 s.
T=${1:-90}; D=~/aw-switch; cd $D; mkdir -p save
DM_DBG=${DM_DBG:-1} DM_SAVE=$D/save setsid ./dmhost patched > run.log 2>&1 < /dev/null &
P=$!; : > rss.log
for i in $(seq 1 $((T/5))); do
  sleep 5; [ -d /proc/$P ] || break
  echo "$((i*5))s rss_kb=$(awk '/VmRSS/{print $2}' /proc/$P/status) vsz_kb=$(awk '/VmSize/{print $2}' /proc/$P/status) thr=$(ls /proc/$P/task | wc -l) avail_mb=$(free -m | awk '/Mem:/{print $7}')" >> rss.log
done
if [ -d /proc/$P ]; then kill -TERM $P; sleep 2; kill -KILL $P 2>/dev/null; echo "encerrado por tempo" >> rss.log; else wait $P; echo "saiu rc=$?" >> rss.log; fi
