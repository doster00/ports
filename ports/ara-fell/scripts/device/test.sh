#!/bin/bash
# R36S: teste que se restaura sozinho. uso: test.sh <segundos> <tag> "<segundos das capturas>" "<injecao>" "<VAR=val ...>"
# mudo durante o teste; ao fim ES de volta e volume em ${VOL:-0} (31/12: gente dormindo). Saída: /home/ark/af-test/<tag>
G=/roms/ports/arafell; T=${1:-120}; TAG=${2:-t1}; SH=" $3 "; INJ=$4; ENVS=$5; O=/home/ark/af-test/$TAG
if [ -z "$TESTE" ]; then
  pgrep -x ua_host >/dev/null && { echo 'jogo aberto: nada feito'; exit 1; }
  rm -rf $O; mkdir -p $O
  sudo systemctl reset-failed aftest 2>/dev/null
  sudo systemd-run --quiet --wait --unit=aftest --uid=ark --setenv=TESTE=1 --setenv=HOME=/home/ark -p RuntimeMaxSec=$((T+90)) -p TimeoutStopSec=30 \
    -p ExecStopPost="+/bin/bash -c 'systemctl start emulationstation; for i in 1 2 3 4 5 6 7 8 9 10; do amixer -q sset Playback ${VOL:-0}; sleep 1; done'" \
    /bin/bash "$(readlink -f "$0")" "$T" "$TAG" "$3" "$INJ" "$ENVS"
  echo "unidade rc=$?" >> $O/info.txt
  for x in threads.txt mem.txt info.txt inject.log; do echo "--- $x"; cat $O/$x 2>/dev/null; done
  echo "ES: $(systemctl is-active emulationstation) vol: $(amixer sget Playback | grep -o '[0-9]*%' | head -1)"; exit
fi
sudo systemctl stop emulationstation; amixer -q sset Playback 0%
for w in $(seq 1 20); do pgrep -x emulationstatio >/dev/null || break; sleep 0.5; done
rm -f $G/shot-*.ppm $G/wshot-*.ppm $G/shot.req $G/prof-*.txt
setsid env $ENVS bash "/roms/ports/Ara Fell.sh" > $O/launcher.log 2>&1 < /dev/null &
[ -n "$INJ" ] && { sudo python3 /home/ark/af-test/inject.py "$INJ" > $O/inject.log 2>&1 & }
T0=$(date +%s); i=0; last=0; left="$SH"
while [ $i -lt $T ]; do
  sleep 1; i=$(( $(date +%s) - T0 )); p=$(pgrep -x ua_host | head -1)
  for x in $left; do [ $i -ge $x ] && { touch $G/shot.req; left=$(echo " $left " | sed "s/ $x / /"); break; }; done
  # PROFAT=<s> nas variaveis: grava 12 s de perfil (com UA_PROF=<hz>) e a CPU por thread
  case "$ENVS" in *PROFAT=*) pa=${ENVS#*PROFAT=}; pa=${pa%% *}; [ $i -ge $pa ] && [ -z "$pd" ] && { pd=1; echo 12 > $G/prof.req; top -H -b -d 8 -n 2 -p $p | grep -A14 "PID" | tail -14 > $O/threads.txt & }; esac
  echo "$i $(sudo cat /sys/kernel/debug/dri/0/summary 2>/dev/null | grep -A8 "ACTIVE$" | grep -m1 "buf\[0\]")" >> $O/scanout.txt
  if [ $((i-last)) -ge 10 ]; then last=$i
    echo "$i s $( [ -n "$p" ] && awk '/VmRSS|VmSwap/{printf "%s%d ",$1,$2/1024}' /proc/$p/status) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) swapfree=$(awk '/SwapFree/{print int($2/1024)}' /proc/meminfo) t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)) gpu=$(cat /sys/class/misc/mali0/device/utilisation 2>/dev/null) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)" >> $O/mem.txt; fi
  [ -n "$p" ] && seen=1; [ -z "$p" ] && [ $i -gt 25 ] && { [ -n "$seen" ] || [ ! -f $G/setup.txt ] || [ -f $G/.setup_done ] || ! pgrep -f "Ara Fell.sh" >/dev/null; } && { echo "ua_host saiu aos $i s" >> $O/info.txt; break; }
done
p=$(pgrep -x ua_host); [ -n "$p" ] && kill $p
for w in $(seq 1 20); do pgrep -x ua_host >/dev/null || break; sleep 1; done
cp $G/log.txt $O/; mv $G/wshot-*.ppm $G/shot-*.ppm $G/prof-*.txt $O/ 2>/dev/null
sudo dmesg | grep -iE "killed process|segfault|out of memory" | tail -3 >> $O/info.txt
