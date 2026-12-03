#!/bin/bash
# cmpbin2.sh "binario[:VAR=valor]" ... : título 100 s cada, esfriando até < 62 °C; perf stat 20 s
cool() { for i in $(seq 1 90); do t=$(cat /sys/class/thermal/thermal_zone0/temp); [ $t -lt 62000 ] && break; sleep 5; done; echo "temp inicial $((t/1000)) C"; }
freqs() { printf "   [%s] %s C" "$1" $(( $(cat /sys/class/thermal/thermal_zone0/temp)/1000 )); for d in /sys/class/devfreq/*; do [ -f $d/cur_freq ] && printf "  %s %d MHz(%s)" ${d##*/} $(( $(cat $d/cur_freq)/1000000 )) $(cat $d/governor 2>/dev/null); done; for c in 0 3; do printf "  cpu%s %d MHz" $c $(( $(cat /sys/devices/system/cpu/cpu$c/cpufreq/scaling_cur_freq)/1000 )); done; echo; }
for spec in "$@"; do
  b=${spec%%:*}; extra=""; [ "$spec" != "$b" ] && extra=${spec#*:}
  cool; freqs antes
  out=/tmp/st-$RANDOM.txt
  ( sleep 55; pid=$(pidof -s $b) || exit 0
    echo ark | sudo -S perf stat -p "$pid" -x, -o $out -e cycles:u,instructions:u,r01:u,r17:u -- sleep 20 2>/dev/null ) &
  ( sleep 8; freqs inicio >> /tmp/freq-$$.txt; sleep 47; freqs meio >> /tmp/freq-$$.txt; sleep 38; freqs fim >> /tmp/freq-$$.txt ) &
  NSMBW_BIN=$b /tmp/vgxrunb.sh 100 NSMBW_NO_REVERB=1 $extra >/dev/null 2>&1
  wait
  freqs depois; cat /tmp/freq-$$.txt; rm -f /tmp/freq-$$.txt
  printf '== %s %s: ' $b "$extra"
  bash /tmp/r36rates3.sh --log /tmp/vgxrun.log
  grep -E "Runtime error|fatal" /tmp/vgxrun.log | head -2
  echo ark | sudo -S cat $out 2>/dev/null | awk -F, '{v[$3]=$1} END{ if (v["cycles:u"]) printf "   IPC %.3f  L1I/mil %.1f  L2refill/mil %.1f\n", v["instructions:u"]/v["cycles:u"], 1000*v["r01:u"]/v["instructions:u"], 1000*v["r17:u"]/v["instructions:u"] }'
done
