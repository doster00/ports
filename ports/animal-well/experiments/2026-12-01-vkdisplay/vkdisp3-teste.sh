#!/bin/bash
# roda vkdisp3 nos modos 0..4 com o ES parado, sem e com Xvfb; religa o ES (volume 30%)
A=/home/ark/aw; L=$A/vkdisp3.log
exec > $L 2>&1
echo "[v3] $(date) inicio"
ES=$(systemctl is-active emulationstation)
sudo systemctl stop emulationstation; sleep 2
echo "[v3] ES: $(systemctl is-active emulationstation)"
echo "[v3] donos do card0:"; sudo fuser -v /dev/dri/card0 2>&1 | tail -n +2
for m in 0 1 2 3 4; do timeout 20 $A/vkdisp3 $m 2>&1 | grep -v arm_release; done
echo "[v3] com Xvfb :1"
mkdir -p /tmp/xkb && cp -f $A/xvfb/xkbcomp /tmp/xkb/
LD_LIBRARY_PATH=$A/xvfb/lib setsid $A/xvfb/Xvfb :1 -screen 0 1024x768x24 -nolisten tcp >/dev/null 2>&1 </dev/null &
XP=$!; sleep 3
sudo fuser -v /dev/dri/card0 2>&1 | tail -n +2
timeout 20 $A/vkdisp3 0 2>&1 | grep -v arm_release
kill $XP; sleep 1
if [ "$ES" = active ]; then sudo systemctl start emulationstation
  for i in 1 2; do sleep 5; amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30% 2>/dev/null; done; fi
echo "[v3] ES: $(systemctl is-active emulationstation); $(date) fim"
