#!/bin/bash
# uso: play-test.sh "<seq inj>" <capturas s,...>  (roda no console; ES deve estar parado ou não)
OUT=/tmp/wbtest; rm -rf $OUT; mkdir -p $OUT
sudo systemctl stop emulationstation; sleep 2
setsid nohup bash "/roms/ports/Wonder Boy.sh" > $OUT/launcher.out 2>&1 < /dev/null &
T0=$(date +%s)
( sudo python3 /tmp/inj.py $1 > $OUT/inj.log 2>&1 ) &
IFS=, read -ra S <<< "$2"
for s in "${S[@]}"; do
  while [ $(( $(date +%s) - T0 )) -lt $s ]; do sleep 1; done
  sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 -f rawvideo -pix_fmt rgb24 $OUT/shot-$s.rgb
  echo "cap $s pid=$(pgrep -x wonderboy)"
done
kill $(pgrep -x wonderboy) 2>/dev/null; sleep 3; kill -9 $(pgrep -x wonderboy) 2>/dev/null
cp /roms/ports/wonderboy/log.txt $OUT/; sudo chmod -R a+r $OUT
sudo systemctl start emulationstation
sleep 3; amixer -q sset Master 30%; sleep 4; amixer -q sset Master 30%
