#!/bin/bash
# uso: WAIT=s ENV="VAR=x ..." HOOK=script bash sos-test.sh
gp() { ps -eo pid,args | awk '$0 ~ /unity6-gles3 \/roms\/ports/ && $0 !~ /awk/ {print $1}'; }
cd /roms/ports/seaofstars
amixer -q sset Master 0
env $ENV setsid bash ./run-console.sh 0 >/tmp/sos-run.out 2>&1 </dev/null &
for i in $(seq 1 ${WAIT:-60}); do sleep 1; amixer -q sset Master 0; [ $i -gt 15 ] && [ -z "$(gp)" ] && break; done
echo "rodou ${i}s"
[ -n "$HOOK" ] && GPID=$(gp) bash "$HOOK"
bash /home/ark/sos-kill.sh
