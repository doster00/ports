#!/bin/bash
set -eu
run=$(cd "$(dirname "$0")" && pwd)
cd /roms/ports/absolum
shader=ca9ce01496c754a2
# The guest changes the host process name after startup.
if ps -eo args= | grep -qE '^([.]?/bin/|/roms/ports/absolum/bin/)absolum-nvn( |$)'; then
    echo 'Absolum is already running' >&2
    exit 1
fi
systemctl is-active --quiet emulationstation
sha256sum nvn/saves/{Config.txt,Save.bin} >"$run/save-before"
mkdir "$run/saves" "$run/dump" "$run/spv"
sed 's/^backbufferScaling: 100$/backbufferScaling: 50/' nvn/saves/Config.txt >"$run/saves/Config.txt"
grep -qx 'backbufferScaling: 50' "$run/saves/Config.txt"
for source in "$PWD"/nvn/spv/*; do
    if [ "${source##*/}" != "$shader.spv" ]; then
        ln -s "$source" "$run/spv/"
    fi
done
cp "$run/$shader.spv" "$run/spv/"
sha256sum bin/absolum-nvn "$run/spv/$shader.spv"
restore() {
    sudo -n systemctl start emulationstation
    amixer -q sset Master 30% || amixer -q sset Playback 30%
    sha256sum nvn/saves/{Config.txt,Save.bin} >"$run/save-after"
    cmp "$run/save-before" "$run/save-after"
}
trap restore EXIT
sudo -n systemctl stop emulationstation
export DM_ROMFS="$PWD/romfs" DM_SPV_DIR="$run/spv" DM_SAVE="$run/saves"
export DM_DUMP_DIR="$run/dump" DM_VK_POOL=0 DM_AUDIO=1 DM_OPMODE=0
timeout -k 5 235 ./bin/absolum-nvn nvn/patched >"$run/handheld.log" 2>&1
