#!/bin/bash
set -eu
mkdir -p /home/ark/rdr-shaders
OUT=$(mktemp -d /home/ark/rdr-diag-XXXXXX)
cd /home/ark/rd-build
cp port/rdr/rdloader "$OUT/rdloader-before"
make -j2 > "$OUT/build.log" 2>&1 || { tail -50 "$OUT/build.log"; exit 1; }
if pgrep -x rdloader >/dev/null || pgrep -x retroarch >/dev/null; then echo 'Device busy'; exit 2; fi
cp /roms/ports/rdr/rd.cfg "$OUT/test.cfg"
printf '\nres_scale=1.0\n' >> "$OUT/test.cfg"
trap 'sudo systemctl start emulationstation; amixer -q sset Playback 0 2>/dev/null' EXIT
sudo systemctl stop emulationstation
cd /roms/ports/rdr
set +e
SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt env RD_SHADER_DUMP=/home/ark/rdr-shaders timeout -k 3 12 /home/ark/rd-build/port/rdr/rdloader -c "$OUT/test.cfg" > "$OUT/test.log" 2>&1
RC=$?
set -e
printf 'result=%s output=%s\n' "$RC" "$OUT"
grep -E 'RD_DIAG|fps|VK:|failed|error' "$OUT/test.log" | tail -65
sudo systemctl start emulationstation; amixer -q sset Playback 0 2>/dev/null
systemctl is-active emulationstation
