#!/bin/bash
# teste com botoes: abre o jogo, aperta uma sequencia, fecha. SEQ="40:start 55:a 70:a ..."
gp() { ps -eo pid,args | awk '$0 ~ /unity6-gles3 \/roms\/ports/ && $0 !~ /awk/ {print $1}'; }
cd /roms/ports/seaofstars
rm -f reports/*.rgba
amixer -q sset Master 0
env $ENV setsid bash ./run-console.sh 0 >/tmp/sos-run.out 2>&1 </dev/null &
t=0
for i in $(seq 1 ${WAIT:-120}); do
  sleep 1; amixer -q sset Master 0
  for s in $SEQ; do [ "${s%%:*}" = "$i" ] && { sudo python3 /home/ark/press.py ${s#*:}; echo "t=$i ${s#*:}"; }; done
  [ $i -gt 15 ] && [ -z "$(gp)" ] && { echo "jogo saiu em ${i}s"; break; }
done
bash /home/ark/sos-kill.sh
