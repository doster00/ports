#!/bin/bash
set -euo pipefail
port=/roms/ports/wonderboy
out=$(mktemp -d /tmp/wb-video-clean.XXXXXX)
echo "$out"
cd "$port"
systemctl is-active --quiet emulationstation
! pgrep -x wonderboy
mkdir "$out/save"
pid=
restore() {
  if [ -n "$pid" ]; then
    kill "$pid" 2>/dev/null || true
    sleep 2
    kill -KILL "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
  fi
  sudo systemctl start emulationstation
  sleep 3
  sudo amixer -q sset Master 30%
}
trap restore EXIT
trap 'exit 130' INT
trap 'exit 143' TERM HUP
sudo systemctl stop emulationstation
export SDL_AUDIODRIVER=alsa
export WB_SO="$port/gamedata/libwb.so" WB_ASSETS="$port/gamedata/assets"
export WB_SAVEDIR="$out/save" XDG_DATA_HOME="$out/save" WB_LOCALE=en
./wonderboy >"$out/game.log" 2>&1 &
pid=$!
capture() {
  sudo timeout 8 ffmpeg -loglevel error -f kmsgrab -i - -vf hwdownload,format=bgr0 \
    -frames:v 1 -f rawvideo -pix_fmt rgb24 "$out/$1.rgb"
}
sleep 28
capture title
for n in 1 2 3; do
  sudo python3 /tmp/wb-graphics-repro-inj-2.py 305
  sleep 6
  capture "confirm-$n"
done
sudo timeout 12 gdb -nx -batch -ex 'set debuginfod enabled off' -ex 'thread apply all bt 10' -p "$pid" >"$out/backtrace.txt" 2>&1 || true
