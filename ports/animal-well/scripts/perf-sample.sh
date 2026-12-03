#!/bin/bash
# RG43H: com o jogo rodando, mede por $1 s (padrão 10): % de CPU por thread do dmhost (utime+stime), carga/frequência da GPU a cada 1 s.
T=${1:-10}; P=$(pgrep -f "dmhost-vk patched|dmhost patched" | head -1); [ -n "$P" ] || { echo "dmhost não está rodando"; exit 1; }
HZ=$(getconf CLK_TCK)
snap() { for t in /proc/$P/task/*; do echo "$(basename $t) $(awk '{print $14+$15}' $t/stat 2>/dev/null) $(tr ' ' '_' < $t/comm 2>/dev/null)"; done; }
snap > /tmp/ps0; G=""; for i in $(seq 1 $T); do sleep 1; G="$G $(cat /sys/class/devfreq/ff320000.gpu/load)"; done; snap > /tmp/ps1
echo "== CPU por thread em $T s (100% = 1 núcleo), pid $P"
join <(sort /tmp/ps0) <(sort /tmp/ps1) | awk -v hz=$HZ -v t=$T '{d=($4-$2)*100/hz/t; tot+=d; if (d>=1) printf "%6.1f%%  %s (tid %s)\n", d, $5, $1} END {printf "%6.1f%%  TOTAL\n", tot}' | sort -rn
echo "== GPU load@freq por segundo:$G"
echo "== CPU: $(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq | tr '\n' ' ') temp $(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)"
