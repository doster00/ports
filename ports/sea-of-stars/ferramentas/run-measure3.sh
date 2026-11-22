#!/bin/bash
# Continuar no save (que ja esta no gameplay) e medir. EXTRA="VAR=x" GPUMAX=hz
L=/roms/ports/seaofstars/launch.log
G=/sys/class/devfreq/ff320000.gpu
OLDMAX=$(cat $G/max_freq)
rm -f /roms/ports/seaofstars/reports/*.rgba
WAIT=400 ENV="SOS_VIDEO_SHOT=400 $EXTRA" SEQ='' bash /home/ark/sos-play.sh > /tmp/play.out 2>&1 &
PLAY=$!
P() { sudo python3 /home/ark/press.py "$1"; }
for i in $(seq 1 150); do grep -q 'PlatformManager.OnInitializationDone' $L 2>/dev/null && break; sleep 1; done
sleep 15; P start; sleep 6; P start; sleep 6; P east
[ -n "$GPUMAX" ] && echo $GPUMAX | sudo tee $G/max_freq >/dev/null && echo "GPU max -> $(cat $G/max_freq)"
sleep 60
bash /home/ark/measure.sh | grep -E 'gpu_load|Cpu\(s\)' | sed -n '1,3p;11p'
echo "temperatura: $(cat /sys/class/thermal/thermal_zone0/temp)"
grep st/fps $L | tail -3
grep -E 'o jogo pediu' $L | head -1
echo $OLDMAX | sudo tee $G/max_freq >/dev/null
kill $PLAY 2>/dev/null; wait $PLAY 2>/dev/null
bash /home/ark/sos-kill.sh
ls /roms/ports/seaofstars/reports/*.rgba
