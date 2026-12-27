#!/bin/bash
# Teste do Okko no RG43H: para o ES, lança pelo launcher, captura 3 telas, mede RAM, encerra e religa o ES.
T=${1:-120}
O=/home/ark/okkotest; rm -rf $O; mkdir -p $O
VOL=$(amixer sget Master 2>/dev/null | grep -o '[0-9]*%' | head -1); echo "volume antes: $VOL" > $O/info.txt
sudo systemctl stop emulationstation; sleep 3
amixer -q sset Master 0 2>/dev/null
cd /roms/ports
setsid nohup bash "/roms/ports/Okko the Exiled.sh" > $O/launch.log 2>&1 < /dev/null &
for t in 30 60 90 $T; do
  sleep $(( t - ${last:-0} )); last=$t
  P=$(pgrep -x ua_host | head -1)
  echo "t=$t pid=$P $(free -m | sed -n 2p) temp=$(cat /sys/class/thermal/thermal_zone0/temp)" >> $O/info.txt
  [ -n "$P" ] && grep -E 'VmRSS|VmSwap' /proc/$P/status >> $O/info.txt
  sudo timeout 10 ffmpeg -loglevel error -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 -f rawvideo -pix_fmt rgb24 $O/shot$t.rgb 2>> $O/info.txt
done
for P in $(pgrep -x ua_host); do kill $P; done
sleep 8
for P in $(pgrep -x ua_host); do kill -9 $P; done
sleep 3
sudo perfnorm 2>/dev/null
sudo systemctl start emulationstation
sleep 6
amixer -q sset Master "${VOL:-30%}" 2>/dev/null
cp /roms/ports/okko/log.txt $O/ 2>/dev/null
echo FIM >> $O/info.txt
