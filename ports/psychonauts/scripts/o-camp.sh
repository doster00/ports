#!/bin/bash
# o-camp.sh TAG "VARS extras" [segundos] ["injeção"] — cena padrão do camp (warp CAMA, B 165-235 s), console resfriado antes.
# Roda no PC (Git Bash); traz o resultado para captures/r36s/TAG.
TAG=$1; EXTRA=$2; T=${3:-420}; INJ0=$4
H=ark@IP-DO-CONSOLE; D=/d/Projetos/ports/psychonauts/captures/r36s/$TAG
ssh $H 'bash /home/ark/psy-cool.sh 66 900'
INJ=${INJ0:-"165:a 175:a 185:a 195:a 205:a 215:a 225:a 235:a"}
ssh $H "bash /home/ark/r36s-test.sh $T $TAG '$INJ' \"PSYNX_LUA_AT=600:LoadNewLevel('CAMA') $EXTRA\"" | tail -8
mkdir -p $D; scp -q -r "$H:/home/ark/psytests/psy-$TAG/*" $D/ 2>/dev/null
for f in $(ssh $H "ls /home/ark/psytests/prof-$TAG* 2>/dev/null"); do scp -q $H:$f $D/; done
grep -E "frame split" $D/psychonauts.log | tail -6
tail -4 $D/mem.txt
