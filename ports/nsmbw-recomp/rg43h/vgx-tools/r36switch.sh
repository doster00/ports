#!/bin/bash
# sw.sh BIN: título; grava trocas de contexto da thread principal (55-70 s) com pilha
B=${1:-WiiCompiled.vgx}; shift
( sleep 55; pid=$(pidof -s $B) || exit 0
  echo ark | sudo -S perf record -q -e context-switches -c 1 --call-graph fp -t $pid -o /tmp/sw.data -- sleep 15 >/dev/null 2>&1 ) &
NSMBW_BIN=$B /tmp/vgxrunb.sh 100 NSMBW_NO_REVERB=1 "$@" >/dev/null 2>&1
wait
grep "scene ->" /tmp/vgxrun.log | awk '{print $4}' | tr '\n' ' '; echo
bash /tmp/r36rates3.sh --log /tmp/vgxrun.log
echo ark | sudo -S perf report -i /tmp/sw.data --stdio --no-children -G --percent-limit 3 2>/dev/null | grep -v "^$" | head -120
