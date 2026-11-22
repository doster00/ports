#!/bin/bash
set -eu
if pgrep -x rdloader >/dev/null || pgrep -x retroarch >/dev/null; then echo 'Device busy'; exit 2; fi
OUT=$(mktemp -d /home/ark/rdr-codex-XXXXXX)
cp /roms/ports/rdr/log.txt "$OUT/previous.log"
cp /roms/ports/rdr/rd.cfg "$OUT/fake.cfg"
printf '\nres_scale=1.0\nwsi=fake\nwidth=1280\nheight=720\n' >> "$OUT/fake.cfg"
restore() { sudo systemctl start emulationstation; }
trap restore EXIT
sudo systemctl stop emulationstation
cd /roms/ports/rdr
set +e
SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt HD_SHOT=120 timeout -k 3 35 ./rdloader -c "$OUT/fake.cfg" > "$OUT/fake.log" 2>&1
RC=$?
set -e
printf 'result=%s output=%s\n' "$RC" "$OUT"
tail -70 "$OUT/fake.log"
ls -l /tmp/hdshot.raw 2>/dev/null || true
