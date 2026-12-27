#!/usr/bin/env bash
set -eu
export GAMEDIR=/roms/ports/boteallotus
export DEVICE_ARCH=aarch64
export controlfolder=/opt/system/Tools/PortMaster
launcher="/roms/ports/Bo - Path of the Teal Lotus.sh"
output="$GAMEDIR/test-rg43h"
deadline=$((SECONDS + 1800))
until [ -f "$launcher" ]; do
    (( SECONDS < deadline )) || exit 2
    sleep 20
done
mkdir -p "$output"
restore_es() {
    sudo -n systemctl start emulationstation
    amixer -q sset Master 30% || true
    systemctl is-active emulationstation
}
if systemctl is-active --quiet emulationstation; then
    sudo -n systemctl stop emulationstation
    trap restore_es EXIT
fi
if [ ! -f "$GAMEDIR/.setup_done" ]; then
    timeout --kill-after=20s 110m bash "$GAMEDIR/setup/patchscript"
    test -f "$GAMEDIR/.setup_done"
fi
ls -l "$GAMEDIR/lib/"libfmod*.so
amixer -q sset Master 30% || true
timeout --kill-after=20s 8m bash "$launcher" </dev/null &
game=$!
for delay in 15 25 35; do
    sleep "$delay"
    kill -0 "$game" 2>/dev/null || break
    sudo -n timeout 10s ffmpeg -hide_banner -loglevel error -y -f kmsgrab -i -         -vf hwdownload,format=bgr0 -frames:v 1 -pix_fmt rgb24         "$output/shot-$(date +%H%M%S).png" || true
done
rc=0
wait "$game" || rc=$?
echo "launcher: $rc"
sleep 5
