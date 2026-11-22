#!/bin/bash
# abre ate o menu do titulo, captura antes/depois de "down" e fecha (nao confirma nada). EXTRA= variaveis.
L=/roms/ports/seaofstars/launch.log
rm -f /roms/ports/seaofstars/reports/*.rgba /tmp/press.log
cd /roms/ports/seaofstars
amixer -q sset Master 0
env SOS_SHOT_TRIGGER=1 $EXTRA setsid bash ./run-console.sh 0 >/tmp/sos-run.out 2>&1 </dev/null &
T0=$(date +%s); el() { echo $(( $(date +%s) - T0 )); }
P() { echo "t=$(el) $1" >> /tmp/press.log; sudo python3 /home/ark/press.py "$1"; sleep 1.5; touch /tmp/sos-shot; }
( while sleep 2; do amixer -q sset Master 0; done ) & VOL=$!
sleep 10
for i in $(seq 1 150); do grep -q 'TitleScreen.bnk' $L 2>/dev/null && break; sleep 1; done
echo "t=$(el) TitleScreen.bnk" >> /tmp/press.log
sleep ${TWAIT:-60}; touch /tmp/sos-shot; P start; sleep 7; P start; sleep 5; touch /tmp/sos-shot; sleep 2
for k in $SEQ; do P $k; sleep 3; done
sleep 3; touch /tmp/sos-shot; sleep 2
kill $VOL; bash /home/ark/sos-kill.sh
cat /tmp/press.log
cd reports && python3 /home/ark/sheet.py /tmp/title.png 1280 720 tela-*.rgba
