#!/bin/bash
# run-t.sh TAG "PORTENV extra" : roda r36s-test.sh 420 s no R36S com a injeção padrão de fase e traz captures/TAG
# Espera o SoC esfriar até <=62 °C antes (comparação frio com frio).
TAG=$1; EXTRA=$2; H=ark@${CONSOLE_IP}; L=/d/Projetos/ports/olija/captures/$TAG
INJ="190:start 200:a 210:a 220:a 240:a 300:right/2 303:left/2 306:right/2 309:left/2 330:right/4 335:left/4 340:a 360:right/4 365:left/4 380:a 390:right/4 395:left/4"
ssh $H 'for i in $(seq 1 60); do t=$(( $(cat /sys/class/thermal/thermal_zone0/temp)/1000 )); [ $t -le 62 ] && break; sleep 10; done; echo "temp inicial $t"'
ssh $H "cd /roms/ports/olija && INJ='$INJ' PORTENV='UA_FRAME_LOG=/tmp/olija-frames.txt $EXTRA' bash r36s-test.sh 420 $TAG 0 '250 300 350 400'" >/dev/null 2>&1
mkdir -p $L; scp -q "$H:/tmp/olija-$TAG/*" $L/; scp -q "$H:/roms/ports/olija/shot-*.ppm" $L/ 2>/dev/null
cat $L/info.txt; ls $L
