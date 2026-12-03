#!/bin/bash
L=/roms/ports/dredge/lib/libil2cpp.so; R=/tmp/dredge-rec3; rm -rf $R; mkdir -p $R
sudo perf probe -q -d 'probe_libil2cpp:*' 2>/dev/null
for p in imAttach=0x1824b90 imDetach=0x1824e38 imSetActive=0x1824afc uidmAttach=0x24a8bcc uidmDetach=0x24a810c uidmDetectJoy=0x24a8214 uidmDetect=0x24a8e08 uidmReload=0x24a8bac uidUpdate=0x24a7790 dimUpdate=0x2f9e1e0 dimFocus=0x2f9d694 dimSetting=0x2f9cc10 dimSaveInit=0x2f9ca90 dimPause=0x2f9d8d4; do
  sudo perf probe -q -x $L -a "$p" 2>>$R/err
done
echo "probes $(sudo perf probe -l 2>/dev/null | wc -l) $(date +%T)" > $R/status
old=$(cat /tmp/dredge-oldpid 2>/dev/null)
for i in $(seq 1 600); do pid=$(pgrep -x ua_host64 | head -1); [ -n "$pid" ] && [ "$pid" != "$old" ] && break; pid=""; sleep 2; done
[ -z "$pid" ] && { echo "sem jogo" >> $R/status; sudo perf probe -q -d 'probe_libil2cpp:*'; exit; }
echo "pid $pid $(date +%T)" >> $R/status
sudo perf record -q -e 'probe_libil2cpp:*' -p $pid -o $R/rec.data -- sleep 600 2>> $R/status
sudo perf probe -q -d 'probe_libil2cpp:*'
sudo perf script -i $R/rec.data -F time,event 2>/dev/null > $R/rec.txt
cp /roms/ports/dredge/log.txt $R/
echo "FIM $(date +%T) $(wc -l < $R/rec.txt)" >> $R/status
