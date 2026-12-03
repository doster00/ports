#!/bin/bash
# Amostra o smaps do cc-nx a cada 4 s, agregando Rss por mapeamento (top 12). Saída: reports/memprobe.log
OUT=/roms/ports/cryptcustodian/reports/memprobe.log; : > $OUT
for i in $(seq 60); do P=$(pgrep -x cc-nx || pgrep -f bin/cryptcustodian-nx | head -1); [ -n "$P" ] && break; sleep 1; done
T0=$(date +%s)
while kill -0 $P 2>/dev/null; do
  echo "== t=$(( $(date +%s)-T0 )) $(grep VmRSS /proc/$P/status) $(grep -E 'MemAvailable|SwapFree' /proc/meminfo | tr -s ' ' | tr '\n' ' ')" >> $OUT
  awk '/^[0-9a-f]+-[0-9a-f]+ /{n=($6==""?"[anon]":$6)} /^Rss:/{r[n]+=$2} /^Swap:/{s[n]+=$2} END{for(k in r) if(r[k]+s[k]>4096) printf "%8d rss %8d swap  %s\n", r[k]/1024, s[k]/1024, k}' /proc/$P/smaps 2>/dev/null | sort -rn | head -12 >> $OUT
  sleep 4
done
