#!/bin/bash
# Espera o tl-nvn e, a cada ${INT:-20} s, registra threads mais ocupadas, E/S do processo e faltas de página majoritárias em ~/tl-test/cpu.log
O=~/tl-test/cpu.log; : > $O
for i in $(seq 1 120); do P=$(pgrep -f tl-test/tl-nvn | head -1); [ -n "$P" ] && break; sleep 0.5; done
[ -n "$P" ] || exit 1; T0=$(date +%s)
while [ -d /proc/$P ]; do
  sleep ${INT:-20}; [ -d /proc/$P ] || break
  { echo "== $(( $(date +%s)-T0 ))s maj=$(awk '/pgmajfault/{print $2}' /proc/vmstat) swpin=$(awk '/pswpin/{print $2}' /proc/vmstat) $(tr '\n' ' ' < /proc/$P/io | awk '{print $1,$2,$3,$4,$9,$10,$11,$12}') load=$(cut -d' ' -f1-3 /proc/loadavg)"
    top -H -b -n1 -d 2 -p $P | sed -n 8,14p | awk '{print $1, $8, $9, $12}'
    grep -E "^(cpu )" /proc/stat; } >> $O
done
