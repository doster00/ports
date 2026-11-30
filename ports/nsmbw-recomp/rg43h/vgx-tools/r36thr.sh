#!/bin/bash
# thr.sh BIN [VAR=valor...]: título 100 s; CPU por thread (55-75 s) + onde cada thread dorme
B=${1:-WiiCompiled.vgx}; shift
( sleep 55; pid=$(pidof -s $B) || exit 0
  for t in /proc/$pid/task/*; do echo "$(basename $t) $(awk '{print $14+$15}' $t/stat)"; done > /tmp/thr0.txt
  : > /tmp/wchan.txt
  for i in $(seq 1 40); do for t in /proc/$pid/task/*; do echo "$(basename $t) $(cat $t/wchan)" >> /tmp/wchan.txt; done; sleep 0.5; done
  for t in /proc/$pid/task/*; do echo "$(basename $t) $(awk '{print $14+$15}' $t/stat)"; done > /tmp/thr1.txt
  join /tmp/thr0.txt /tmp/thr1.txt | awk '{d=($3-$2)/20; if (d>1) printf "%5.1f%% tid %s\n", d, $1}' | sort -rn > /tmp/thr.txt
  awk '{c[$1" "$2]++} END{for(k in c) print c[k], k}' /tmp/wchan.txt | sort -k2,2 -k1,1rn > /tmp/wchan2.txt
  echo "temp $(cat /sys/class/thermal/thermal_zone0/temp) freq $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)" >> /tmp/thr.txt ) &
NSMBW_BIN=$B /tmp/vgxrunb.sh 100 NSMBW_NO_REVERB=1 "$@" >/dev/null 2>&1
wait
grep "scene ->" /tmp/vgxrun.log | tr '\n' ' '; echo
bash /tmp/r36rates3.sh --log /tmp/vgxrun.log
cat /tmp/thr.txt
for t in $(awk '{print $3}' /tmp/thr.txt | head -4); do echo "tid $t: $(grep "^[0-9]* $t " /tmp/wchan2.txt | awk '{printf "%s=%s ", $3, $1}')"; done
