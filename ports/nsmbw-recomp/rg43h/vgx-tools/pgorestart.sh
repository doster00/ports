#!/bin/bash
# para qualquer rodada anterior do instrumentado e abre de novo
for p in $(pgrep -f "^bash /tmp/pgorun.sh"); do kill $p; done
for p in $(pgrep -x WiiCompiled.pgo); do kill -9 $p; done
pkill -9 -x WiiCompiled.pgo 2>/dev/null
sleep 1
cd /roms/ports/nsmbw
[ -f pgo/WiiCompiled.pgogen ] && mv pgo/WiiCompiled.pgogen .
rm -f pgo/dsp_coef.bin pgo/cacert.pem pgo/*.profraw
ls
nohup bash /tmp/pgorun.sh 900 >/dev/null 2>&1 &
sleep 50
grep -E "Runtime error|fatal|rate:|scene" /tmp/pgorun.log | tail -4
pgrep -f "^/roms/ports/nsmbw/WiiCompiled.pgogen" >/dev/null && echo RODANDO
