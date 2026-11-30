#!/bin/bash
# r36stat.sh: perf stat de 20 s no título (a partir do segundo 55), contadores de front-end e memória
(
  sleep 55
  pid=$(pidof -s WiiCompiled.vgx) || exit 1
  echo ark | sudo -S perf stat -p "$pid" -x, -o /tmp/stat1.txt \
     -e cycles:u,instructions:u,r01:u,r02:u,r14:u,r03:u,r05:u -- sleep 10 2>/dev/null
  echo ark | sudo -S perf stat -p "$pid" -x, -o /tmp/stat2.txt \
     -e cycles:u,instructions:u,r16:u,r17:u,r10:u,r12:u -- sleep 10 2>/dev/null
) &
/tmp/vgxrun.sh 80 >/dev/null 2>&1
wait
cat /tmp/stat1.txt /tmp/stat2.txt
grep "rate:" /tmp/vgxrun.log | tail -6
