#!/bin/bash
# Uso (no console): t.sh <segundos> "<env>"  — roda run-test com memprobe e resume
cd /roms/ports/cryptcustodian
(sudo bash memprobe.sh &)
AGG_SHOTS="${SHOTS:-500}" AGG_ENV="$2" AGG_INPUT="${INPUT:-}" bash run-test.sh $1 >/tmp/cc-test.out 2>&1
grep -E "CC_ROMFS_MMAP|STOP|EXIT=|FLOOR_HIT" reports/run.log | head
grep XX_FPS reports/run.log | awk '{print $2}' | tr '\n' ' '; echo
grep "^==" reports/memprobe.log | awk '{print $2, $4, $7}' | tr '\n' ';'; echo
grep "^==" -A2 reports/memprobe.log | tail -3
