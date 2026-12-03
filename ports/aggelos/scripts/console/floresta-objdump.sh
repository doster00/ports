#!/bin/bash
P=/roms/ports/aggelos; S=/tmp/agg-saves-fl
rm -rf $S; mkdir -p $S; cp -p $P/saves/* $S/
( for i in $(seq 1 30); do sleep 1; PID=$(pgrep -x aggelos-nx) && break; done
  sleep 62; sudo python3 /tmp/objcount.py $PID 0 > /tmp/oc.txt 2>&1
  sudo python3 /tmp/objdump.py $PID -1 0x180 8 > /tmp/od.txt 2>&1
  sudo python3 /tmp/objdump.py $PID 32 0x180 4 > /tmp/od2.txt 2>&1 ) &
cd $P; AGG_ENV="T2_SAVE_DIR=$S" AGG_INPUT="40:start 46:b 53:b 60:b" AGG_SHOTS="66" bash run-test.sh 72 > /tmp/agg-fl.out 2>&1
wait
cut -c1-200 /tmp/oc.txt; cat /tmp/od.txt; echo ----; head -40 /tmp/od2.txt
