#!/bin/bash
# R36S: New Game com saves vazios (cópia em /tmp), amostra RSS + memória do Mali por processo + MemAvailable a cada 0,5 s.
# Uso: newgame-mem.sh <segundos> "<AGG_ENV extra>" ; saída em /roms/ports/aggelos/reports/ngmem.log
P=/roms/ports/aggelos; S=/tmp/agg-saves-ng
rm -rf $S; mkdir -p $S
OUT=$P/reports/ngmem.log; : > $OUT
( sleep 8
  PID=$(pgrep -n aggelos-nx); T0=$(date +%s.%N)
  while kill -0 $PID 2>/dev/null; do
    t=$(awk -v a=$(date +%s.%N) -v b=$T0 'BEGIN{printf "%.1f", a-b+8}')
    rss=$(awk '/^VmRSS/{print $2}' /proc/$PID/status)
    gpu=$(sudo awk 'NR==1{print $2}' /sys/kernel/debug/mali0/gpu_memory 2>/dev/null)
    av=$(awk '/^MemAvailable/{print $2}' /proc/meminfo)
    echo "t=$t rssKB=$rss gpuPages=$gpu availKB=$av" >> $OUT
    sleep 0.5
  done ) &
cd $P; AGG_ENV="T2_SAVE_DIR=$S T2_MEMORY_FLOOR_MIB=8 $2" AGG_INPUT="${AGG_INPUT:-40:start 46:b 53:b 60:b 67:b 74:b 81:b}" AGG_SHOTS="999" bash run-test.sh ${1:-95} > /tmp/agg-ng.out 2>&1
wait
