#!/bin/bash
# Teste no R36S que se restaura sozinho. Uso: r36s-test.sh <segundos> <tag> "<segundos das capturas>" "<injecao>" "<VAR=val ...>"
# Volume SEMPRE 0 (pedido do usuario, 20/12/2026): zerado antes, durante e depois de religar o ES. Nunca restaura volume anterior.
# KEEPSAVE=1 (nas variaveis) continua com os saves do teste anterior.
G=/roms/ports/souldiers; T=${1:-120}; TAG=${2:-t1}; SH=" $3 "; INJ=$4; ENVS=$5; O=/tmp/so-$TAG
if [ -z "$TESTE" ]; then
  # TESTDATA=<pasta> (24/12/2026): o teste joga com uma copia dessa pasta como data/; o data/ do usuario espera em data.user e volta no fim, pelo proprio console
  if [ -n "$TESTDATA" ]; then pgrep -x ua_host >/dev/null && { echo 'jogo aberto: nada feito'; exit 1; }
    [ -d $G/data.user ] || mv $G/data $G/data.user; rm -rf $G/data; cp -r "$TESTDATA" $G/data; sync; fi
  rm -rf $O; mkdir -p $O; amixer -q sset Playback 0%
  sudo systemctl reset-failed sotest 2>/dev/null
  sudo systemd-run --quiet --wait --unit=sotest --uid=ark --setenv=TESTE=1 --setenv=MEMDUMP="$MEMDUMP" --setenv=HOME=/home/ark -p RuntimeMaxSec=$((T+90)) -p TimeoutStopSec=45 \
    -p ExecStopPost="+/bin/bash -c 'perfnorm >/dev/null 2>&1; if [ -d $G/data.user ]; then rm -rf $G/data; mv $G/data.user $G/data; sync; fi; amixer -q sset Playback 0%; systemctl start emulationstation; for i in 1 2 3 4 5 6 7 8; do amixer -q sset Playback 0%; sleep 1; done'" \
    /bin/bash "$(readlink -f "$0")" "$T" "$TAG" "$3" "$INJ" "$ENVS"
  echo "unidade rc=$?" >> $O/info.txt
  for x in mem.txt info.txt inject.log; do echo "--- $x"; cat $O/$x 2>/dev/null; done
  echo "ES: $(systemctl is-active emulationstation) vol: $(amixer sget Playback | grep -o '[0-9]*%' | head -1)"
  exit
fi
sudo systemctl stop emulationstation; amixer -q sset Playback 0%
for w in $(seq 1 20); do pgrep -x emulationstatio >/dev/null || break; sleep 0.5; done
rm -f $G/shot-*.ppm $G/wshot-*.ppm $G/shot.req $G/prof-*.txt $G/prof.req
setsid env SO_DETACHED=1 $ENVS bash "/roms/ports/Souldiers.sh" > $O/launcher.log 2>&1 < /dev/null &
DRV=
case "$INJ" in
  "") ;;
  drive:*) sudo rm -f $G/log.txt; sudo python3 /tmp/so-drive.py $O "${INJ#drive:}" > $O/inject.log 2>&1 & DRV=$! ;;   # o teste acaba quando o roteiro acaba
  *) sudo python3 /tmp/so-inject.py "$INJ" > $O/inject.log 2>&1 & ;;
esac
# laco por relogio de parede: sob pressao de memoria cada volta demora mais que 1 s
T0=$(date +%s); i=0; last=0; left="$SH"; DUMPS=" ${MEMDUMP:-} "
while [ $i -lt $T ]; do
  sleep 1; i=$(( $(date +%s) - T0 )); p=$(pgrep -x ua_host | head -1)
  for x in $left; do [ $i -ge $x ] && { touch $G/shot.req; left=$(echo " $left " | sed "s/ $x / /"); break; }; done
  for x in $DUMPS; do [ $i -ge $x ] && [ -n "$p" ] && { sudo cat /proc/$p/smaps > $O/smaps-$x.txt; sudo cat /sys/kernel/debug/mali0/gpu_memory > $O/gpu-$x.txt 2>/dev/null; cat /proc/meminfo > $O/meminfo-$x.txt; case "$ENVS" in *UA_PROF=*) echo 15 > $G/prof.req;; esac; DUMPS=$(echo " $DUMPS " | sed "s/ $x / /"); break; }; done
  echo "$i $(sudo cat /sys/kernel/debug/dri/0/summary 2>/dev/null | grep -A8 "ACTIVE$" | grep -m1 "buf\[0\]")" >> $O/scanout.txt
  if [ $((i-last)) -ge 10 ]; then last=$i
    amixer -q sset Playback 0%
    echo "$i s $( [ -n "$p" ] && awk '/VmRSS|VmSwap/{printf "%s%d ",$1,$2/1024}' /proc/$p/status) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) swapfree=$(awk '/SwapFree/{print int($2/1024)}' /proc/meminfo) t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)) gpu=$(cat /sys/class/misc/mali0/device/utilisation 2>/dev/null) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)" >> $O/mem.txt
  fi
  [ -n "$DRV" ] && ! kill -0 $DRV 2>/dev/null && { echo "roteiro acabou aos $i s" >> $O/info.txt; break; }
  [ -z "$p" ] && [ $i -gt 25 ] && { echo "ua_host saiu aos $i s" >> $O/info.txt; break; }
done
p=$(pgrep -x ua_host); [ -n "$p" ] && kill $p
for w in $(seq 1 25); do pgrep -x ua_host >/dev/null || break; sleep 1; done
cp $G/log.txt $O/; cp /tmp/so-frames.txt $O/frames.txt 2>/dev/null; rm -f /tmp/so-frames.txt; mv $G/wshot-*.ppm $O/ 2>/dev/null; mv $G/shot-*.ppm $G/prof-*.txt $O/ 2>/dev/null; ls $O >> $O/info.txt
dmesg | grep -iE "killed process|segfault|out of memory" | tail -3 >> $O/info.txt
