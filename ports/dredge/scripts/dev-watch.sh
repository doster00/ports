#!/bin/bash
# dev-watch.sh <rotulo>: so observa. Espera o ua_host64 (ate 15 min), depois 4 min de RSS + capturas.
L=${1:-w}; R=/tmp/dredge-$L; mkdir -p $R
for i in $(seq 1 450); do pid=$(pgrep -x ua_host64 | head -1); [ -n "$pid" ] && break; sleep 2; done
[ -z "$pid" ] && { echo "sem ua_host64" > $R/mon.txt; echo FIM > $R/fim; exit; }
echo "ua_host64 pid=$pid $(date +%T)" > $R/mon.txt
for i in $(seq 1 24); do
  sleep 10
  kill -0 $pid 2>/dev/null || { echo "t=$((i*10)) ua_host64 saiu" >> $R/mon.txt; break; }
  rss=$(awk '/VmRSS/{print int($2/1024)}' /proc/$pid/status)
  echo "t=$((i*10)) rss=${rss}MB avail=$(free -m | awk '/Mem:/{print $7}')MB cpu=$(ps -o pcpu= -p $pid)" >> $R/mon.txt
  [ $((i % 2)) = 0 ] && sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 $R/shot-$((i*10)).png 2>>$R/ffmpeg.err
done
cp /roms/ports/dredge/log.txt /roms/ports/dredge/patchlog.txt $R/ 2>/dev/null
echo FIM > $R/fim
