#!/bin/bash
set -euo pipefail

port_dir=$(cd -- "$(dirname -- "$0")" && pwd)
cd "$port_dir"
restart_es=0
cleanup() {
    if ((restart_es)); then
        sudo systemctl start emulationstation
        amixer -q sset Master 30% || amixer -q sset Playback 30% || true
    fi
}
trap cleanup EXIT

if systemctl is-active --quiet emulationstation; then
    restart_es=1
    sudo systemctl stop emulationstation
fi

export DM_ROMFS="$port_dir/romfs" DM_SPV_DIR="$port_dir/nvn/spv" DM_SAVE="$port_dir/nvn/saves"
export DM_DBG=1 DM_VK_POOL=0 DM_AUDIO=1
mkdir -p "$DM_SAVE"
timeout -k 4 78 bash ../Absolum.sh &
pid=$!
sleep 50
for shot in 50 62; do
    if ! kill -0 "$pid" 2>/dev/null; then break; fi
    sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgra \
        -frames:v 1 -f rawvideo -pix_fmt rgb24 "$port_dir/nvn-boot-$shot.rgb" || true
    if [ "$shot" = 50 ]; then sleep 12; fi
done
wait "$pid" || true
tail -n 20 log.txt
