#!/bin/bash
# run-walk.sh TAG "PORTENV extra": mesma entrada até a fase, anda 5 s para a direita (360-365 s), capturas 355/370
TAG=$1; EXTRA=$2; H=ark@${CONSOLE_IP}; L=/d/Projetos/ports/olija/captures/$TAG
INJ="190:start 200:a 210:a 220:a 240:a 360:right/5 382:left/2"
ssh $H 'for i in $(seq 1 60); do t=$(( $(cat /sys/class/thermal/thermal_zone0/temp)/1000 )); [ $t -le 62 ] && break; sleep 10; done; echo "temp inicial $t"'
ssh $H "cd /roms/ports/olija && INJ='$INJ' PORTENV='UA_FRAME_LOG=/tmp/olija-frames.txt $EXTRA' bash r36s-test.sh 395 $TAG 0 '375 390'" >/dev/null 2>&1
mkdir -p $L; scp -q "$H:/tmp/olija-$TAG/*" $L/; scp -q "$H:/roms/ports/olija/shot-*.ppm" $L/ 2>/dev/null
cat $L/inject.log; grep "^\[fps\]" $L/log.txt | tail -3 | cut -c1-90
