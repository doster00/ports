#!/bin/bash
# dev-run.sh <segundos> <rotulo>: abre o DREDGE com o ES parado, captura a tela e mata no fim
T=${1:-150}; L=${2:-run}
P=/roms/ports/dredge; R=/tmp/dredge-$L; mkdir -p $R
sudo systemctl stop emulationstation; sleep 2
cd /roms/ports
setsid nohup bash "/roms/ports/DREDGE.sh" > $R/launcher.log 2>&1 < /dev/null &
for i in $(seq 1 $((T/10))); do
  sleep 10
  pid=$(pgrep -x ua_host64 | head -1)
  rss=$( [ -n "$pid" ] && awk '/VmRSS/{print int($2/1024)}' /proc/$pid/status )
  echo "t=$((i*10)) pid=$pid rss=${rss}MB avail=$(free -m | awk '/Mem:/{print $7}')MB" >> $R/mon.txt
  if [ $((i % 3)) = 0 ] && [ -n "$pid" ]; then
    sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 $R/shot-$((i*10)).png 2>>$R/ffmpeg.err
  fi
done
for p in $(pgrep -x ua_host64); do kill $p; done; sleep 3
for p in $(pgrep -x ua_host64); do kill -9 $p; done
pkill -x gptokeyb2 2>/dev/null; sudo perfnorm 2>/dev/null
sudo systemctl start emulationstation
( sleep 8; amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30% ) &
cp $P/log.txt $R/ 2>/dev/null
echo FIM
