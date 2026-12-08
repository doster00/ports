#!/bin/bash
# uso (no console): bash /tmp/bc-test.sh <segundos> <rotulo> [VAR=valor ...]
S=${1:-120}; L=${2:-t}; shift 2
P=/roms/ports/battlechasers; OUT=$P/reports/run-$L; mkdir -p "$OUT"
amixer -q sset Playback 0
sudo systemctl stop emulationstation; sleep 2
touch $P/shots; rm -rf $P/reports/shots
env "$@" setsid nohup bash $P/launch.sh >$OUT/nohup.log 2>&1 </dev/null &
for i in $(seq 1 $S); do
  sleep 1; amixer -q sset Playback 0
  pid=$(pgrep -f '[u]nity6-gles3' | head -1)
  [ $((i % 15)) = 0 ] && echo "$i pid=$pid $(grep -E 'VmRSS' /proc/$pid/status 2>/dev/null) $(free -m | awk '/Mem/{print "avail="$7}')" >>$OUT/mem.txt
  [ $i -gt 20 ] && [ -z "$pid" ] && { echo "saiu em $i s" >>$OUT/mem.txt; break; }
done
pkill -TERM -f '[u]nity6-gles3'; sleep 3; pkill -KILL -f '[u]nity6-gles3'
cp $P/launch.log $OUT/ 2>/dev/null; cp -r $P/reports/shots $OUT/ 2>/dev/null; cp $P/setup.log $OUT/ 2>/dev/null
ls $P/reports >$OUT/reports-ls.txt
sudo systemctl start emulationstation; sleep 8; amixer -q sset Playback 0; sleep 5; amixer -q sset Playback 0
echo fim
