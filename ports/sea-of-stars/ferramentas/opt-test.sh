#!/bin/bash
# menu de opcoes do titulo: abre (SOS_INVOKE em ~90 s), captura, B, captura, B, captura. EXTRA= variaveis adicionais
L=/roms/ports/seaofstars/launch.log
rm -f /roms/ports/seaofstars/reports/*.rgba /tmp/press.log
cd /roms/ports/seaofstars
amixer -q sset Master 0
env SOS_SHOT_TRIGGER=1 SOS_INVOKE="${INV:-90:TitleScreenMobile::OnOptions}" SMQ_DUMP_AT=${DAT:-100} \
    SMQ_DUMP_INST="${DUMP:-OptionsScreenMobile,TitleScreenMobile}" $EXTRA setsid bash ./run-console.sh 0 >/tmp/sos-run.out 2>&1 </dev/null &
T0=$(date +%s); el() { echo $(( $(date +%s) - T0 )); }
P() { echo "t=$(el) $1" >> /tmp/press.log; sudo python3 /home/ark/press.py "$1"; sleep 1.5; touch /tmp/sos-shot; }
S() { echo "t=$(el) shot" >> /tmp/press.log; touch /tmp/sos-shot; }
( while sleep 2; do amixer -q sset Master 0; done ) & VOL=$!
sleep 10
for i in $(seq 1 150); do grep -q 'TitleScreen.bnk' $L 2>/dev/null && break; sleep 1; done
echo "t=$(el) TitleScreen.bnk" >> /tmp/press.log
sleep 30; P start; sleep 7; P start
while [ $(el) -lt 98 ]; do sleep 1; done; S
for k in ${SEQ:-down down east}; do sleep 3; P $k; done
while [ $(el) -lt 122 ]; do sleep 1; done; S; P south
sleep 6; S; sleep 12; P south; sleep 6; S
while [ $(el) -lt ${TOTAL:-170} ]; do sleep 1; done; S; sleep 2
kill $VOL; bash /home/ark/sos-kill.sh
cat /tmp/press.log
cd reports && python3 /home/ark/sheet.py /tmp/opt.png 1280 720 tela-*.rgba
