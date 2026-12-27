#!/bin/bash
# Psychonauts no R36S: teste que se restaura sozinho (unidade systemd com tempo-limite; ExecStopPost religa o ES).
# Roda o lançador real (Psychonauts.sh) como o menu o roda, com o ES parado. Volume SEMPRE 0 (pedido do usuário): zerado antes, durante e 8 s depois de religar o ES, que o devolve a 40%.
# Uso: r36s-test.sh <segundos> <tag> "<injecao: 'seg:botao ...'>" "<VAR=val ...>"
# Saída: /home/ark/psytests/psy-<tag>/ (fora do /tmp: o /tmp é tmpfs e vai para o zram) (mem.txt a cada 5 s, scanout.txt a cada 2 s, logs do jogo copiados no fim).
G=/roms/ports/psychonauts; T=${1:-120}; TAG=${2:-t1}; INJ=$3; ENVS=$4; O=/home/ark/psytests/psy-$TAG; mkdir -p /home/ark/psytests
if [ -z "$TESTE" ]; then
  # O jogo grava autosave: o teste usa uma CÓPIA; userdata.user = dados do usuário, devolvidos no fim (também se o teste cair).
  [ -d $G/userdata.user ] && { echo 'userdata.user de um teste anterior ainda existe: conferir antes'; exit 1; }
  mv $G/userdata $G/userdata.user && cp -r $G/userdata.user $G/userdata && sync || exit 1
  rm -rf $O; mkdir -p $O; amixer -q sset Playback 0%
  sudo -n systemctl reset-failed psytest 2>/dev/null
  sudo -n systemd-run --quiet --wait --collect --unit=psytest --uid=ark --gid=ark --setenv=TESTE=1 --setenv=HOME=/home/ark --setenv=STACKS="$STACKS" \
    -p RuntimeMaxSec=$((T+90)) -p TimeoutStopSec=45 -p KillSignal=SIGTERM \
    -p ExecStopPost="+/bin/bash -c 'sleep 2; if [ -d $G/userdata.user ]; then rm -rf $G/userdata; mv $G/userdata.user $G/userdata; sync; fi; amixer -q sset Playback 0%; systemctl start emulationstation; for i in 1 2 3 4 5 6 7 8; do amixer -q sset Playback 0%; sleep 1; done'" \
    /bin/bash "$(readlink -f "$0")" "$T" "$TAG" "$INJ" "$ENVS"
  echo "unidade rc=$?" >> $O/info.txt
  sleep 4
  for x in info.txt mem.txt inject.log; do echo "--- $x"; cat $O/$x 2>/dev/null; done
  echo "ES: $(systemctl is-active emulationstation)  jogo vivo: $(pgrep -x psychonauts.aar || echo nenhum)  vol: $(amixer sget Playback | grep -o '[0-9]*%' | head -1)"
  echo "govs: $(cat /sys/devices/system/cpu/cpufreq/policy0/scaling_governor) $(cat /sys/class/devfreq/ff400000.gpu/governor) $(cat /sys/class/devfreq/dmc/governor) cpumax=$(cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq)"
  exit
fi
echo "início $(date) T=$T ENVS=$ENVS INJ=$INJ" > $O/info.txt
sudo -n systemctl stop emulationstation; amixer -q sset Playback 0%
for w in $(seq 1 20); do pgrep -x emulationstatio >/dev/null || break; sleep 0.5; done
rm -rf $G/logs/frames
setsid env PSY_DETACHED=1 $ENVS bash /roms/ports/Psychonauts.sh > $O/launcher-out.log 2>&1 < /dev/null &
LP=$!
INJP=; [ -n "$INJ" ] && { sudo -n python3 /home/ark/psy-inject.py "$INJ" > $O/inject.log 2>&1 & INJP=$!; }
T0=$(date +%s); i=0; last=-5; lasts=-2
while [ $i -lt $T ]; do
  sleep 1; i=$(( $(date +%s) - T0 )); p=$(pgrep -x psychonauts.aar | head -1)
  for x in $STACKS; do [ $i -ge $x ] && { sudo -n bash /home/ark/psy-stacks.sh $O/stacks-$x.txt 10 & STACKS=$(echo " $STACKS " | sed "s/ $x / /"); }; done
  if [ $((i-lasts)) -ge 2 ]; then lasts=$i
    v=$(amixer sget Playback | grep -o '[0-9]*%' | head -1); [ "$v" = 0% ] || { echo "$i s volume estava em $v, zerado" >> $O/info.txt; amixer -q sset Playback 0%; }
    echo "$i $(sudo -n cat /sys/kernel/debug/dri/0/summary 2>/dev/null | grep -A8 "ACTIVE$" | grep -m1 "buf\[0\]" | grep -o "addr: 0x[0-9a-f]*")" >> $O/scanout.txt
  fi
  if [ $((i-last)) -ge 5 ]; then last=$i
    echo "$i s $( [ -n "$p" ] && awk '/VmRSS|RssAnon|RssFile|RssShmem|VmSwap/{printf "%s%d ",$1,$2/1024}' /proc/$p/status) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) swapfree=$(awk '/SwapFree/{print int($2/1024)}' /proc/meminfo) t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) gpu=$(cat /sys/class/devfreq/ff400000.gpu/cur_freq) gload=$(cat /sys/class/devfreq/ff400000.gpu/load 2>/dev/null) ld=$(cut -d' ' -f1 /proc/loadavg)" >> $O/mem.txt
    [ -n "$p" ] && [ $((i % 30)) -lt 5 ] && { ps -L -o tid,pcpu,comm -p $p > $O/threads-$i.txt 2>/dev/null; sudo -n cat /sys/kernel/debug/mali0/gpu_memory > $O/gpumem-$i.txt 2>/dev/null; }
    [ -n "$p" ] && [ $((i % 30)) -lt 5 ] && { (for t in /proc/$p/task/*; do echo "$(basename $t) $(cut -d' ' -f14,15 $t/stat) $(cat $t/comm)"; done > $O/.a; sleep 1; for t in /proc/$p/task/*; do echo "$(basename $t) $(cut -d' ' -f14,15 $t/stat)"; done > $O/.b; join $O/.a $O/.b | awk '{d=($5+$6)-($2+$3); if(d>2) printf "%s %s %d%%\n",$1,$4,d}' > $O/thrnow-$i.txt) & }
  fi
  [ -z "$p" ] && [ $i -gt 20 ] && ! kill -0 $LP 2>/dev/null && { echo "jogo/lançador saiu aos $i s" >> $O/info.txt; break; }
done
p=$(pgrep -x psychonauts.aar)
[ -n "$p" ] && { echo "TERM no jogo aos $i s" >> $O/info.txt; kill -TERM $p; }
for w in $(seq 1 30); do pgrep -x psychonauts.aar >/dev/null || break; sleep 1; done
p=$(pgrep -x psychonauts.aar); [ -n "$p" ] && { echo "KILL no jogo" >> $O/info.txt; kill -KILL $p; }
for w in $(seq 1 15); do kill -0 $LP 2>/dev/null || break; sleep 1; done
cp $G/logs/launcher.log $G/logs/psychonauts.log $G/logs/stage.txt $G/logs/early.txt $G/logs/psychonauts-stdout.log $O/ 2>/dev/null
[ -d $G/logs/frames ] && cp -r $G/logs/frames $O/
dmesg | grep -iE "killed process|segfault|out of memory|mali" | tail -5 >> $O/info.txt
[ -n "$INJP" ] && sudo -n kill $INJP 2>/dev/null
echo "fim $(date)" >> $O/info.txt
