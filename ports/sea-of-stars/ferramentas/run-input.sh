#!/bin/bash
L=/roms/ports/seaofstars/launch.log
rm -f /roms/ports/seaofstars/reports/*.rgba
WAIT=260 ENV="SOS_SHOT_TRIGGER=1 ST_INPUT_DIAG=1 SOS_INPUT_PROBE=1 $EXTRA" SEQ='' bash /home/ark/sos-play.sh > /tmp/play.out 2>&1 &
PLAY=$!
P() { echo "$(date +%s) $1" >> /tmp/press.log; sudo python3 /home/ark/press.py "$1"; sleep 1.5; touch /tmp/sos-shot; }
rm -f /tmp/press.log
for i in $(seq 1 150); do grep -q 'TitleScreen.bnk' $L 2>/dev/null && break; sleep 1; done
sleep 60; touch /tmp/sos-shot; sleep 1; P start; sleep 7; P start; sleep 8; P up; sleep 3; P east; sleep 5; P down; sleep 3; P down; sleep 3; P right; sleep 3; P south; sleep 6; P down; sleep 3; P east
sleep 8
kill $PLAY 2>/dev/null; wait $PLAY 2>/dev/null
bash /home/ark/sos-kill.sh
cat /tmp/press.log
grep -E 'st/btn|st/input\] (layout|controller|face)|touch' $L | grep -v 'inject event' | awk '!s[$0]++' | head -40
ls /roms/ports/seaofstars/reports/
