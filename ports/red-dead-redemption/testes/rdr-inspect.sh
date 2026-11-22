#!/bin/bash
set -u
hostname
uname -m
getconf GNU_LIBC_VERSION
free -m
ps -eo pid,comm,args | grep -E 'rdloader|retroarch|emulationstation|unity|gmloader' | grep -v grep || true
ls -lt /roms/ports/rdr/*.log /home/ark/rd*.log /home/ark/rd-extra.cfg /home/ark/rdtest.sh /home/ark/rd-build/port/rdr/rdloader /roms/ports/rdr/rdloader 2>/dev/null
cat /home/ark/rd-extra.cfg /home/ark/rdtest.sh 2>/dev/null
for f in /roms/ports/rdr/rd.cfg /roms/ports/rdr/rd-run.cfg; do
    if [ -f "$f" ]; then printf '\n%s\n' "$f"; cat "$f"; fi
done
find /home/ark -maxdepth 2 -type f -iname '*rd*log*' -printf '%T@ %p\n' 2>/dev/null | sort -nr | head -12
for f in /roms/ports/rdr/launch.log /roms/ports/rdr/log.txt /home/ark/rdtest.log /home/ark/rd.log; do
    if [ -f "$f" ]; then printf '\n%s\n' "$f"; tail -100 "$f"; fi
done
sha256sum /home/ark/rd-build/src/rd_main.cpp /home/ark/rd-build/port/rdr/rdloader /roms/ports/rdr/rdloader 2>/dev/null
