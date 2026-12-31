#!/bin/bash
# nulo.sh SEG [VAR=1 ...]  (no console) mede a logica com video nulo em ~/hp1x, sem parar o ES. Recusa se houver jogo aberto. Limite de tempo proprio.
D=/home/ark/hp1x; T=$1; shift
if [ "$HP_IN" != 1 ]; then
  pgrep -x hp1 >/dev/null && { echo "ja rodando"; exit 1; }
  J=$(ps -eo comm,args | grep -E 'retroarch|/roms[0-9]*/ports/.*\.sh|gptokeyb' | grep -v grep | head -3); [ -n "$J" ] && { echo "ha jogo aberto, nao rodo: $J"; exit 2; }
  exec sudo -n systemd-run --unit=hp1x-nulo --collect --quiet --uid=ark --gid=ark -p RuntimeMaxSec=$((T+40)) -E HP_IN=1 -E HOME=/home/ark /bin/bash "$D/nulo.sh" "$T" "$@"
fi
cd $D; rm -f done run.out mon.txt; chmod +x hp1; mkdir -p hdd
( while :; do P=$(pgrep -x hp1 | head -1); echo "$(date +%s) t=$(cat /sys/class/thermal/thermal_zone0/temp) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) rss=$(awk '/VmRSS/{print int($2/1024)}' /proc/$P/status 2>/dev/null) mem=$(awk '/MemAvail/{a=$2}/SwapFree/{s=$2}END{print int(a/1024)"/"int(s/1024)}' /proc/meminfo) $(top -H -b -n1 -w 200 -p ${P:-1} | awk 'NR>7&&NR<14{printf "%s:%s ",$12,$9}')"; sleep 5; done > mon.txt ) & M=$!
env HP_NULL=1 HP_AUDIO=0 HP_SECS=$T SDL_VIDEODRIVER=dummy "$@" timeout -s INT -k 8 $((T+10)) ./hp1 /roms/ports/hp1ss/gamedata/assets hdd > run.out 2>&1
echo "rc=$?" >> run.out; kill $M; touch done
