#!/bin/bash
# Espera o tl-nvn e tira fotos de memória (rollup + maiores mapeamentos por endereço) nos segundos dados.
OUT=~/tl-test/mem; mkdir -p $OUT; rm -f $OUT/*
for i in $(seq 1 60); do P=$(pgrep -f tl-test/tl-nvn | head -1); [ -n "$P" ] && break; sleep 0.5; done
T0=$(date +%s)
for s in ${SECS:-3 6 8 10 12}; do
  while [ $(( $(date +%s) - T0 )) -lt $s ]; do sleep 0.2; done; [ -d /proc/$P ] || break
  f=$OUT/t$s.txt; { grep -E "RssAnon|RssFile|VmSwap" /proc/$P/status
  echo ==MAPS; sudo -n awk '/^[0-9a-f]+-/{reg=$1; name=$6; if(name=="")name="[anon]"; next} /^Rss:/{r=$2} /^Swap:/{if(r+$2>8192) printf "%8d rss %8d swap %s %s\n", r, $2, reg, name}' /proc/$P/smaps | sort -rn | head -20
  } > $f 2>&1
done
