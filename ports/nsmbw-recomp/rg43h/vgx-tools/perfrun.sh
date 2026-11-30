#!/bin/bash
# no aparelho: roda o jogo 75 s e grava perf de 20 s a partir dos 45 s
( sleep 45; P=$(pidof WiiCompiled.vgx); echo ark | sudo -S perf record -F 499 -g -p $P -o /tmp/perf.data -- sleep 20 >/tmp/perfrec.log 2>&1 ) &
/tmp/vgxrun.sh 75
sleep 3
echo ark | sudo -S chmod 644 /tmp/perf.data
echo ark | sudo -S perf report -i /tmp/perf.data --no-children --sort comm,dso,sym --stdio 2>/dev/null | grep -v "^#" | grep "%" | head -60 > /tmp/perf_top.txt
echo ark | sudo -S perf report -i /tmp/perf.data --no-children --sort comm --stdio 2>/dev/null | grep "%" | head -20 > /tmp/perf_threads.txt
