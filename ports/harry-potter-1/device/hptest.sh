#!/bin/bash
# hptest.sh SEG [VAR=1 ...]  (no console) roda ~/hp1x/hp1; tempo limite proprio e o systemd religa o ES no fim, mesmo sem SSH
D=/home/ark/hp1x; T=$1; shift
if [ "$HP_IN" != 1 ]; then
  pgrep -x hp1 >/dev/null && { echo "ja rodando"; exit 1; }
  exec sudo -n systemd-run --unit=hp1x-test --collect --quiet --uid=ark --gid=ark -p RuntimeMaxSec=$((T+40)) \
    -p "ExecStopPost=+/bin/bash -c 'echo 520000000 > /sys/class/devfreq/ff400000.gpu/max_freq; /usr/bin/amixer -q sset Playback 0; /bin/systemctl start emulationstation; for i in 1 2 3 4 5 6 7 8; do /usr/bin/amixer -q sset Playback 0; sleep 1; done'" -E HP_IN=1 -E HOME=/home/ark /bin/bash "$D/hptest.sh" "$T" "$@"
fi
# GPUMAX=hz limita a GPU so durante o teste (o ExecStopPost devolve 520 MHz, o valor do sistema)
for v in "$@"; do case $v in GPUMAX=*) echo ${v#*=} | sudo -n tee /sys/class/devfreq/ff400000.gpu/max_freq >/dev/null;; esac; done
# volume sempre 0: ha gente dormindo perto do console (31/12/2026)
amixer -q sset Playback 0; cd $D; sudo -n systemctl stop emulationstation; amixer -q sset Playback 0; sleep 1; rm -f done run.out mon.txt; chmod +x hp1; mkdir -p hdd
source /opt/system/Tools/PortMaster/control.txt >/dev/null 2>&1; get_controls >/dev/null 2>&1; export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
( while :; do amixer -q sset Playback 0; P=$(pgrep -x hp1 | head -1); echo "$(date +%s) t=$(cat /sys/class/thermal/thermal_zone0/temp) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) gpu=$(($(cat /sys/class/devfreq/ff400000.gpu/cur_freq)/1000000)) rss=$(awk '/VmRSS/{print int($2/1024)}' /proc/$P/status 2>/dev/null) mem=$(awk '/MemAvail/{a=$2}/SwapFree/{s=$2}END{print int(a/1024)"/"int(s/1024)}' /proc/meminfo) $(top -H -b -n1 -w 200 -p ${P:-1} | awk 'NR>7&&NR<14{printf "%s:%s ",$12,$9}')"; sleep 5; done > mon.txt ) & M=$!
env HP_MUDO=1 HP_SECS=$T "$@" timeout -s INT -k 8 $((T+10)) ./hp1 /roms/ports/hp1ss/gamedata/assets hdd > run.out 2>&1
echo "rc=$?" >> run.out; kill $M; touch done
