#!/bin/bash
P=/roms/ports/aggelos; S=/tmp/agg-saves-leve
rm -rf $S; mkdir -p $S
( for i in $(seq 1 30); do sleep 1; PID=$(pgrep -x aggelos-nx) && break; done
  sleep 92; sudo python3 /tmp/objcount.py $PID 0 > /tmp/oc-leve.txt 2>&1
  sudo perf stat -e cycles,instructions,r16,r17 -t $PID -- sleep 3 2> /tmp/ps-leve.txt ) &
cd $P; AGG_ENV="T2_SAVE_DIR=$S" AGG_INPUT="40:start 46:b 53:b 60:b 67:b 74:b 81:b 88:right/1.5" AGG_SHOTS="97" bash run-test.sh 104 > /tmp/agg-leve.out 2>&1
wait
cut -c1-260 /tmp/oc-leve.txt; grep -E "cycles|instr|r1[67]" /tmp/ps-leve.txt; grep XX_FPS $P/reports/run.log | tail -3 | cut -c1-30; tail -2 $P/reports/run.log
