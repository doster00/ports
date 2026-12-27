#!/usr/bin/env bash
root=/roms/ports/boteallotus
tail -n 9 "$root/patchlog.txt"
pgrep -x pmu | while read -r pid; do
    ps -p "$pid" -o pid,etime,pcpu,rss,nlwp,stat
    ps -L -p "$pid" -o tid,time,pcpu,stat,wchan:20
    cat "/proc/$pid/io"
done
df -h /roms
free -m
for zone in /sys/class/thermal/thermal_zone*/temp; do cat "$zone"; done
find "$root/gamedata/Bo_Data" -maxdepth 1 -type f -printf '%T@ %s %f\n' | sort -nr | head -6
