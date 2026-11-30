#!/bin/bash
set -eu
G=/roms/ports/nsmbw
D=$G/diag16-original
mkdir -p "$D"
for f in WiiCompiled.vgx port.env; do
  [ -f "$D/$f" ] || cp -p "$G/$f" "$D/$f"
done
md5sum "$G/WiiCompiled.vgx" "$D/WiiCompiled.vgx" "$G/port.env" "$D/port.env"
grep -E '^(export )?(GXV_|NSMBW_|AURORA_|SDL_)' "$G/port.env"
ps -eo pid,comm | grep -E 'Wii|emulationstation' || true
cat /sys/class/thermal/thermal_zone0/temp
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq
find /sys/class/devfreq -maxdepth 2 -name '*freq*' -o -name '*load*'
perf --version
sudo -n true
