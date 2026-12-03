#!/bin/bash
set -u
L=/roms/ports/dredge/lib/libil2cpp.so
R=$(mktemp -d /tmp/dredge-newgame.XXXXXX)
cleanup() { sudo perf probe -q -d 'probe_libil2cpp:ng_*' 2>/dev/null; }
trap cleanup EXIT
S1='m0=+20(%x1):x64 m1=+28(%x1):x64 m2=+36(%x1):x64 m3=+44(%x1):x64'
i=0
for a in 0x1d76440 0x1d7645c 0x1d76494 0x1d764e0 0x314985c 0x314149c 0x3141554 0x3141610 0x1a7c938 0x1a7bc64 0x1a7c994 0x1a7c9bc 0x1a7bcb4 0x315196c 0x31519c4 0x31519e4 0x3151a04 0x16aa500 0x16aa55c 0x16aa580 0x16aa5a4 0x15d96f4 0x15d8408 0x15d9750 0x15d9774 0x15d1900 0x15d97b8 0x16a7958 0x16a79b4 0x16a79d8 0x16a79fc 0x1a7c404 0x1a7c460 0x1a7c484 0x1a7c75c 0x1a7bc08 0x1a7bc88 0x1a7bcac; do
 i=$((i+1)); sudo perf probe -q -x "$L" -a "ng_ex$i=$a $S1" 2>>"$R/err"
done
sudo perf probe -q -x "$L" -a "ng_fsc=0x333d064 $S1" 2>>"$R/err"
echo "READY $R" > /tmp/dredge-newgame-ready
for i in $(seq 1 450); do pid=$(pgrep -x ua_host64 | head -1); [ -n "$pid" ] && break; sleep 2; done
[ -n "${pid:-}" ] || exit 1
sudo perf record -q -e 'probe_libil2cpp:ng_*' -p "$pid" -o "$R/rec.data" -- sleep 300 2>>"$R/err"
sudo perf script -i "$R/rec.data" -F time,event,trace 2>/dev/null > "$R/rec.txt"
cp /roms/ports/dredge/log.txt "$R/log.txt"
echo DONE > "$R/done"
