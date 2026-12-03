#!/bin/bash
L=/roms/ports/dredge/lib/libil2cpp.so; R=/tmp/dredge-rec2; rm -rf $R; mkdir -p $R
sudo perf probe -q -d 'probe_libil2cpp:*' 2>/dev/null
S1='m0=+20(%x1):x64 m1=+28(%x1):x64 m2=+36(%x1):x64 m3=+44(%x1):x64 m4=+52(%x1):x64 m5=+60(%x1):x64'
S0='m0=+20(%x0):x64 m1=+28(%x0):x64 m2=+36(%x0):x64 m3=+44(%x0):x64 m4=+52(%x0):x64 m5=+60(%x0):x64'
S2='m0=+20(%x2):x64 m1=+28(%x2):x64 m2=+36(%x2):x64 m3=+44(%x2):x64 m4=+52(%x2):x64 m5=+60(%x2):x64'
i=0
for a in 0x1d76440 0x1d7645c 0x1d76494 0x1d764e0 0x314985c 0x314149c 0x3141554 0x3141610 0x1a7c938 0x1a7bc64 0x1a7c994 0x1a7c9bc 0x1a7bcb4 0x315196c 0x31519c4 0x31519e4 0x3151a04 0x16aa500 0x16aa55c 0x16aa580 0x16aa5a4 0x15d96f4 0x15d8408 0x15d9750 0x15d9774 0x15d1900 0x15d97b8 0x16a7958 0x16a79b4 0x16a79d8 0x16a79fc 0x1a7c404 0x1a7c460 0x1a7c484 0x1a7c75c 0x1a7bc08 0x1a7bc88 0x1a7bcac; do
  i=$((i+1)); sudo perf probe -q -x $L -a "ex$i=$a $S1" 2>>$R/err
done
sudo perf probe -q -x $L -a "elog=0x1a56d34 $S0" 2>>$R/err
sudo perf probe -q -x $L -a "notif1=0x2e029dc $S2" 2>>$R/err
sudo perf probe -q -x $L -a "notif2=0x2e02e00 $S2" 2>>$R/err
sudo perf probe -q -x $L -a "fsc=0x333d064 $S1" 2>>$R/err
echo "probes $(sudo perf probe -l 2>/dev/null | wc -l) $(date +%T)" > $R/status
old=$(cat /tmp/dredge-oldpid 2>/dev/null)
for i in $(seq 1 600); do pid=$(pgrep -x ua_host64 | head -1); [ -n "$pid" ] && [ "$pid" != "$old" ] && break; pid=""; sleep 2; done
[ -z "$pid" ] && { echo "sem jogo" >> $R/status; sudo perf probe -q -d 'probe_libil2cpp:*'; exit; }
echo "pid $pid $(date +%T)" >> $R/status
sudo perf record -q -g --call-graph fp -e 'probe_libil2cpp:*' -p $pid -o $R/rec.data -- sleep 300 2>> $R/status
sudo perf probe -q -d 'probe_libil2cpp:*'
sudo perf script -i $R/rec.data -F time,event,trace,ip,dso 2>/dev/null > $R/rec.txt
awk '/libil2cpp/ && $2 ~ /x/ {print $1; exit}' /proc/$pid/maps > $R/base 2>/dev/null
cp /roms/ports/dredge/log.txt $R/
echo "FIM $(date +%T) $(wc -l < $R/rec.txt)" >> $R/status
