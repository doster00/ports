#!/bin/bash
# no console: espera a fase (GUILayer_HUD no log), espera mais $1 s e mede a CPU de cada thread do ua_host por $2 s
G=/roms/ports/souldiers; W=${1:-20}; D=${2:-20}
for i in $(seq 1 600); do grep -q "GUILayer_HUD.*loaded" $G/log.txt 2>/dev/null && break; sleep 1; done
sleep $W; p=$(pgrep -x ua_host | head -1); [ -z "$p" ] && { echo "sem ua_host"; exit 1; }
snap() { for t in /proc/$p/task/*; do echo "$(basename $t) $(cat $t/comm 2>/dev/null | tr ' ' _) $(awk '{print $14+$15}' $t/stat 2>/dev/null)"; done; }
snap > /tmp/th0; sleep $D; snap > /tmp/th1
join <(sort /tmp/th0) <(sort /tmp/th1) | awk -v d=$D -v hz=$(getconf CLK_TCK) '{c=($5-$3)*100/(d*hz); if (c>=1) printf "%5.1f%%  %s\n", c, $2}' | sort -rn | head -15
echo "t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)"
