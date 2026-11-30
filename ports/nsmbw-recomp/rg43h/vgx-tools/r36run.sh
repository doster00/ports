#!/bin/bash
# no R36S: roda 90 s pelo vgxrun e mede aos 60 s
command -v perfmax; ls /usr/local/bin | grep -i perf
( sleep 60; bash /tmp/hw.sh > /tmp/hw.txt 2>&1 ) &
/tmp/vgxrun.sh 90
cat /tmp/hw.txt
grep -E "rate:|scene ->|display:|GL:" /tmp/vgxrun.log | head -30
