#!/bin/bash
# amostra 25 s: GPU, DMC, CPU e threads do jogo
gp() { ps -eo pid,args | awk '$0 ~ /unity6-gles3 \/roms\/ports/ && $0 !~ /awk/ {print $1}'; }
P=$(gp); echo "pid=$P"
echo "governors: cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor) gpu=$(cat /sys/class/devfreq/ff320000.gpu/governor) dmc=$(cat /sys/class/devfreq/dmc/governor)"
for i in $(seq 1 10); do
  echo "t$i gpu_load=$(cat /sys/class/devfreq/ff320000.gpu/load) gpu_max=$(cat /sys/class/devfreq/ff320000.gpu/max_freq) dmc=$(cat /sys/class/devfreq/dmc/cur_freq) dmc_load=$(cat /sys/class/devfreq/dmc/load) cpu=$(cat /sys/devices/system/cpu/cpu[0-3]/cpufreq/scaling_cur_freq | tr '\n' ' ')"
  sleep 1
done
echo "vmstat (si/so = swap in/out KB/s):"; vmstat 2 6
top -H -b -n 2 -d 10 -p $P | awk '/^top -/{n++} n==2' | sed -n '1,5p;7,22p'
