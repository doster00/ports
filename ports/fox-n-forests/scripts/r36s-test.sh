#!/bin/bash
# Teste no R36S que se restaura sozinho. Uso: r36s-test.sh <segundos> <tag> "<segundos das capturas>" ["12:start 20:a"]
# Corpo (TESTE=1) roda numa unidade systemd; ExecStopPost religa o ES mesmo em falha, limite estourado ou SSH caido.
G=/roms/ports/foxnforests; T=${1:-120}; TAG=${2:-t1}; SH=" $3 "; INJ=$4; ENVS=$5; O=/tmp/fox-$TAG
if [ -z "$TESTE" ]; then
  rm -rf $O; mkdir -p $O
  amixer sget Playback | grep -o '[0-9]*%' | head -1 > $O/vol
  sudo systemctl reset-failed foxtest 2>/dev/null
  # --wait: volta assim que o teste terminar (ou o jogo cair)
  sudo systemd-run --quiet --wait --unit=foxtest --uid=ark --setenv=TESTE=1 --setenv=HOME=/home/ark -p RuntimeMaxSec=$((T+60)) -p TimeoutStopSec=15 \
    -p ExecStopPost="+/bin/bash -c 'perfnorm >/dev/null 2>&1; systemctl start emulationstation; sleep 5; amixer -q sset Playback \$(cat $O/vol)'" \
    /bin/bash "$(readlink -f "$0")" "$T" "$TAG" "$3" "$INJ" "$ENVS"
  echo "unidade rc=$?" >> $O/info.txt
  for x in mem.txt info.txt inject.log; do echo "--- $x"; cat $O/$x 2>/dev/null; done; echo "ES: $(systemctl is-active emulationstation) vol: $(amixer sget Playback | grep -o '[0-9]*%' | head -1)"
  exit
fi
sudo systemctl stop emulationstation; sleep 2; amixer -q sset Playback 0%
rm -f $G/shot-*.ppm $G/shot.req $G/prof-*.txt $G/prof.req
# saves criados pelo proprio teste: comeca sempre do zero, guardando o que houver
[ -d $G/data ] && mv $G/data $O/data.antes
setsid env $ENVS bash "/roms/ports/FOX n FORESTS.sh" > $O/launcher.log 2>&1 < /dev/null &
[ -n "$INJ" ] && sudo python3 /tmp/fox-inject.py "$INJ" > $O/inject.log 2>&1 &
for i in $(seq 1 $T); do
  sleep 1; p=$(pgrep -x ua_host | head -1)
  case "$SH" in *" $i "*) touch $G/shot.req;; esac
  if [ $((i%10)) = 0 ]; then echo "$i s $( [ -n "$p" ] && awk '/VmRSS|VmSwap/{printf "%s%d ",$1,$2/1024}' /proc/$p/status) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000))" >> $O/mem.txt; fi
  [ -z "$p" ] && [ $i -gt 15 ] && { echo "ua_host saiu aos $i s" >> $O/info.txt; break; }
done
p=$(pgrep -x ua_host); [ -n "$p" ] && kill $p
for w in $(seq 1 10); do pgrep -x ua_host >/dev/null || break; sleep 1; done
cp $G/log.txt $O/; cp -r $G/data $O/data.teste; rm -rf $G/data; [ -d $O/data.antes ] && mv $O/data.antes $G/data; mv $G/shot-*.ppm $G/prof-*.txt $O/ 2>/dev/null; ls $O >> $O/info.txt; dmesg | grep -iE "killed process|segfault" | tail -3 >> $O/info.txt
