#!/bin/bash
# Valfaris (copia do teste do Souldiers): teste no R36S que se restaura sozinho; scanout.txt = buffer do painel a cada segundo. Uso: r36s-test.sh <segundos> <tag> "<segundos das capturas>" "<injecao>" "<VAR=val ...>"
# r36s-test3 (23/12/2026 noite): volume 0 durante o teste e 30% ao religar o ES (AGENTS.md); VF_CPU/VF_GPU (Hz/kHz) = teto de CPU/GPU so no teste,
# restaurado para o valor de antes (lido no inicio) no ExecStopPost, mesmo se o SSH cair.
# KEEPSAVE=1 (nas variaveis) continua com os saves do teste anterior.
G=/roms/ports/valfaris; T=${1:-120}; TAG=${2:-t1}; SH=" $3 "; INJ=$4; ENVS=$5; O=/tmp/vf-$TAG
if [ -z "$TESTE" ]; then
  rm -rf $O; mkdir -p $O; amixer -q sset Playback 0%
  C0=$(cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq); G0=$(cat /sys/class/devfreq/ff400000.gpu/max_freq)
  RESTORE="echo $C0 > /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq; echo $G0 > /sys/class/devfreq/ff400000.gpu/max_freq"
  echo "clocks antes: cpu $C0 gpu $G0" > $O/info.txt
  sudo systemctl reset-failed vftest 2>/dev/null
  sudo systemd-run --quiet --wait --unit=vftest --uid=ark --setenv=TESTE=1 --setenv=MEMDUMP="$MEMDUMP" --setenv=PRE="$PRE" --setenv=VF_CPU="$VF_CPU" --setenv=VF_GPU="$VF_GPU" --setenv=HOME=/home/ark -p RuntimeMaxSec=$((T+90)) -p TimeoutStopSec=45 \
    -p ExecStopPost="+/bin/bash -c '$RESTORE; amixer -q sset Playback 0%; systemctl start emulationstation; for i in 1 2 3 4 5 6; do amixer -q sset Playback 0%; sleep 1; done; amixer -q sset Playback 30%'" \
    /bin/bash "$(readlink -f "$0")" "$T" "$TAG" "$3" "$INJ" "$ENVS"
  echo "unidade rc=$?" >> $O/info.txt; echo "clocks depois: cpu $(cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq) gpu $(cat /sys/class/devfreq/ff400000.gpu/max_freq)" >> $O/info.txt
  for x in mem.txt info.txt inject.log; do echo "--- $x"; cat $O/$x 2>/dev/null; done
  echo "ES: $(systemctl is-active emulationstation) vol: $(amixer sget Playback | grep -o '[0-9]*%' | head -1)"
  exit
fi
sudo systemctl stop emulationstation; amixer -q sset Playback 0%
for w in $(seq 1 20); do pgrep -x emulationstatio >/dev/null || break; sleep 0.5; done
[ -n "$VF_CPU" ] && echo $VF_CPU | sudo tee /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq >/dev/null
[ -n "$VF_GPU" ] && echo $VF_GPU | sudo tee /sys/class/devfreq/ff400000.gpu/max_freq >/dev/null
echo "clocks teste: cpu $(cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq) gpu $(cat /sys/class/devfreq/ff400000.gpu/max_freq)" >> $O/info.txt
[ -n "$PRE" ] && eval "$PRE"
rm -f $G/shot-*.ppm $G/shot.req $G/prof-*.txt $G/prof.req
setsid env $ENVS bash "/roms/ports/Valfaris.sh" > $O/launcher.log 2>&1 < /dev/null &
DRV=
case "$INJ" in
  "") ;;
  drive:*) sudo rm -f $G/log.txt; sudo python3 /tmp/vf-drive.py $O "${INJ#drive:}" > $O/inject.log 2>&1 & DRV=$! ;;   # o teste acaba quando o roteiro acaba
  *) sudo python3 /tmp/vf-inject.py "$INJ" > $O/inject.log 2>&1 & ;;
esac
# laco por relogio de parede: sob pressao de memoria cada volta demora mais que 1 s
T0=$(date +%s); i=0; last=0; left="$SH"; DUMPS=" ${MEMDUMP:-} "
while [ $i -lt $T ]; do
  sleep 1; i=$(( $(date +%s) - T0 )); p=$(pgrep -x ua_host | head -1)
  for x in $left; do [ $i -ge $x ] && { touch $G/shot.req; left=$(echo " $left " | sed "s/ $x / /"); break; }; done
  for x in $DUMPS; do [ $i -ge $x ] && [ -n "$p" ] && { sudo cat /proc/$p/smaps > $O/smaps-$x.txt; sudo cat /sys/kernel/debug/mali0/gpu_memory > $O/gpu-$x.txt 2>/dev/null; cat /proc/meminfo > $O/meminfo-$x.txt; case "$ENVS" in *UA_PROF=*) echo 15 > $G/prof.req;; esac; DUMPS=$(echo " $DUMPS " | sed "s/ $x / /"); break; }; done
  echo "$i $(sudo cat /sys/kernel/debug/dri/0/summary | grep -A8 "ACTIVE$" | grep -m1 "buf\[0\]" | grep -o "addr: 0x[0-9a-f]*")" >> $O/scanout.txt   # page flips: o buffer no painel muda?
  if [ $((i-last)) -ge 10 ]; then last=$i
    amixer -q sset Playback 0%
    echo "$i s $( [ -n "$p" ] && awk '/VmRSS|VmSwap/{printf "%s%d ",$1,$2/1024}' /proc/$p/status) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) swapfree=$(awk '/SwapFree/{print int($2/1024)}' /proc/meminfo) t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)) gpu=$(cat /sys/class/misc/mali0/device/utilisation 2>/dev/null) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) gpuf=$(cat /sys/class/devfreq/ff400000.gpu/cur_freq) dmc=$(cat /sys/class/devfreq/dmc/cur_freq)" >> $O/mem.txt
  fi
  [ -n "$DRV" ] && ! kill -0 $DRV 2>/dev/null && { echo "roteiro acabou aos $i s" >> $O/info.txt; break; }
  [ -z "$p" ] && [ $i -gt 25 ] && { echo "ua_host saiu aos $i s" >> $O/info.txt; break; }
done
p=$(pgrep -x ua_host); [ -n "$p" ] && kill $p
for w in $(seq 1 25); do pgrep -x ua_host >/dev/null || break; sleep 1; done
cp $G/log.txt $O/; mv $G/shot-*.ppm $G/prof-*.txt $O/ 2>/dev/null; ls $O >> $O/info.txt
dmesg | grep -iE "killed process|segfault|out of memory" | tail -3 >> $O/info.txt
