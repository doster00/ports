#!/bin/bash
# espera o npfb-nvn e tira fotos de memória aos segundos dados
OUT=~/npfb-test/mem; mkdir -p $OUT; rm -f $OUT/*
for i in $(seq 1 60); do P=$(pgrep -f npfb-test/npfb-nvn | head -1); [ -n "$P" ] && break; sleep 1; done
T0=$(date +%s)
for s in 20 40 55 68; do
  while [ $(( $(date +%s) - T0 )) -lt $s ]; do sleep 1; done; [ -d /proc/$P ] || break
  f=$OUT/t$s.txt; { cat /proc/meminfo; echo ==ROLLUP; sudo -n cat /proc/$P/smaps_rollup
  echo ==MAPS; sudo -n awk '/^[0-9a-f]+-/{name=$6; if(name=="")name="[anon]"; next} /^Rss:/{r[name]+=$2} /^Swap:/{w[name]+=$2} END{for(n in r) if(r[n]+w[n]>4096) printf "%8d rss %8d swap %s\n", r[n], w[n], n}' /proc/$P/smaps | sort -rn | head -25
  echo ==MALI; sudo -n sh -c 'cat /sys/kernel/debug/mali*/gpu_memory 2>/dev/null; cat /sys/kernel/debug/mali0/ctx/*/mem_profile 2>/dev/null | head -40; ls /sys/kernel/debug/ 2>&1 | head -30'
  echo ==SLAB; grep -E "Slab|KernelStack|PageTables|VmallocUsed|Shmem|Mapped|AnonPages|Unevict" /proc/meminfo; } > $f 2>&1
done
