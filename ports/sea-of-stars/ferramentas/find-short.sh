#!/bin/bash
# sessao curta (titulo): ENV extra em $EXTRA; espera SECS s e fecha. uso: EXTRA="SOS_FIND_CLASS=x" SECS=90 bash find-short.sh
cd /roms/ports/seaofstars
amixer -q sset Master 0
env $EXTRA setsid bash ./run-console.sh 0 >/tmp/sos-run.out 2>&1 </dev/null &
( for i in $(seq 1 $((${SECS:-90}/2))); do amixer -q sset Master 0; sleep 2; done ) 
bash /home/ark/sos-kill.sh
