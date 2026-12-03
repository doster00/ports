#!/bin/bash
# Uso: floresta-perf.sh ["VAR=x ..."]  (env extra, ex.: "AGG_PREFETCH=3"). Mede fps, perfil e r17 (refill de L2) da thread principal.
X="$1"
P=/roms/ports/aggelos; S=/tmp/agg-saves-fl
rm -rf $S; mkdir -p $S; cp -p $P/saves/* $S/
( for i in $(seq 1 30); do sleep 1; PID=$(pgrep -x aggelos-nx) && break; done
  sleep 62; sudo python3 /tmp/objcount.py $PID 0 > /tmp/oc.txt 2>&1
  sudo perf record -q -e cpu-clock -F 999 -t $PID -o /tmp/agg/pf.data -- sleep 6 >/dev/null 2>&1
  sudo perf report -i /tmp/agg/pf.data --stdio --no-children --sort dso,sym 2>/dev/null | grep -v "^#" | grep -v "^$" | head -25 > /tmp/pf.txt
  sudo perf report -i /tmp/agg/pf.data --stdio --no-children --sort sym -F overhead,sym 2>/dev/null | grep -E "0x0*813" | head -0
  sudo perf script -i /tmp/agg/pf.data -F ip 2>/dev/null | awk '{print substr($1,1,length($1)-2)}' | sort | uniq -c | sort -rn | head -25 > /tmp/pf-ip.txt
  sudo perf stat -e cycles,instructions,L1-dcache-load-misses,r17 -t $PID -- sleep 6 2> /tmp/ps.txt ) &
cd $P; AGG_ENV="T2_SAVE_DIR=$S AGG_WAIT_STATS=1 $X" AGG_INPUT="40:start 46:b 53:b 60:b" AGG_SHOTS="70" bash run-test.sh 90 > /tmp/agg-fl.out 2>&1
wait
cut -c1-200 /tmp/oc.txt; cat /tmp/pf.txt /tmp/pf-ip.txt /tmp/ps.txt | cut -c1-150
grep -E "AGG_PREFETCH|STOP|EXIT" $P/reports/run.log | head; grep -E "XX_FPS|AGG_WAITS" $P/reports/run.log | tail -12 | cut -c1-200
