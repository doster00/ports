#!/bin/bash
set -euo pipefail

port_dir=$(cd -- "$(dirname -- "$0")" && pwd)
cd "$port_dir/data"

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

export T2_DISPLAY_BACKEND=sdl T2_IMAGE_FILE_MAP=1 SDL_NO_SIGNAL_HANDLERS=1
export T2_SAVE_DIR="$port_dir/saves" T2_MEMORY_FLOOR_MIB=48 XX_ASPECT=preserve
mkdir -p "$T2_SAVE_DIR"
timeout -k 4 35 "$port_dir/bin/absolum-nx" > "$port_dir/boot.log" 2>&1 &
pid=$!
sleep 12
if kill -0 "$pid" 2>/dev/null; then
    sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 \
        -frames:v 1 "$port_dir/boot.png" || true
fi
wait "$pid" || true
tail -n 45 "$port_dir/boot.log"
