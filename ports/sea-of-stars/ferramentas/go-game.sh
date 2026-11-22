#!/bin/bash
# abre o jogo, entra no save (Start, Start, A) e fica TOTAL s; capturas a cada passo. ENV extra em $EXTRA.
# uso: TOTAL=280 EXTRA="VAR=x" bash go-game.sh
L=/roms/ports/seaofstars/launch.log
gp() { ps -eo pid,args | awk '$0 ~ /unity6-gles3 \/roms\/ports/ && $0 !~ /awk/ {print $1}'; }
rm -f /roms/ports/seaofstars/reports/*.rgba /tmp/press.log
# medicoes comparaveis: espera esfriar (ate 6 min)
for i in $(seq 1 72); do [ $(cat /sys/class/thermal/thermal_zone0/temp) -lt ${COOL:-60000} ] && break; sleep 5; done
echo "temp inicial $(cat /sys/class/thermal/thermal_zone0/temp) (esperou $((i*5-5)) s)" >> /tmp/press.log
cd /roms/ports/seaofstars
amixer -q sset Master 0
env SOS_SHOT_TRIGGER=1 $EXTRA setsid bash ./run-console.sh 0 >/tmp/sos-run.out 2>&1 </dev/null &
T0=$(date +%s)
el() { echo $(( $(date +%s) - T0 )); }
P() { echo "t=$(el) $1" >> /tmp/press.log; sudo python3 /home/ark/press.py "$1"; sleep 1.5; touch /tmp/sos-shot; }
( while sleep 2; do amixer -q sset Master 0; done ) & VOL=$!
sleep 10   # o launch.sh recria o launch.log; antes disso o arquivo ainda e o da sessao anterior
for i in $(seq 1 150); do grep -q 'TitleScreen.bnk' $L 2>/dev/null && break; sleep 1; done
echo "t=$(el) TitleScreen.bnk" >> /tmp/press.log
sleep 60; touch /tmp/sos-shot; P start; sleep 7; P start; sleep 5; P east   # menu: Continue (em cima) ja vem selecionado; "down" iria para New Game
sleep 12; P start          # Continue cai na cinematica de abertura: START pula
sleep 25; touch /tmp/sos-shot
while [ $(el) -lt ${TOTAL:-280} ]; do sleep 20; touch /tmp/sos-shot; [ -z "$(gp)" ] && { echo "jogo saiu t=$(el)" >> /tmp/press.log; break; }; done
[ -n "$HOOK" ] && GPID=$(gp) bash "$HOOK" >> /tmp/press.log 2>&1
kill $VOL
bash /home/ark/sos-kill.sh
cat /tmp/press.log
ls /roms/ports/seaofstars/reports/ | grep rgba
