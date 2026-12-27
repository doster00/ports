#!/usr/bin/env bash
set -eu
if [ "$#" -ne 1 ] || [ ! -f "$1/default.xex" ] || [ ! -d "$1/Data" ]; then
  echo "Uso: $0 <pasta com default.xex e Data>" >&2
  exit 2
fi
repo="$HOME/witcher2/tw2de_nx"
sysroot="$HOME/witcher2/runtime-deps/overlay"
libs="$sysroot/usr/lib/aarch64-linux-gnu"
if [ ! -f "$libs/ld-linux-aarch64.so.1" ]; then
  echo "Prepare as bibliotecas ARM64 com fetch-linux-runtime.sh." >&2
  exit 2
fi
assets=$(realpath -- "$1")
run=$(mktemp -d "$HOME/witcher2/boot-linux.XXXXXX")
boot_seconds=${W2_BOOT_SECONDS:-120}
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cd "$run"
printf 'Log: %s/boot.log\n' "$run"
set +e
/usr/bin/time -v timeout -k 5s "${boot_seconds}s" qemu-aarch64 -cpu cortex-a53 -L "$sysroot" \
  "$libs/ld-linux-aarch64.so.1" --library-path "$libs:$libs/pulseaudio" \
  "$repo/out/linux/tw2de" --game_data_root "$assets" --update_data_root "$assets" --user_data_root "$run/user" \
  --cache_root "$run/cache" --vfs_path_index "$run/vfs-index.bin" --log_file "$run/game.log" --log_diagnostics >boot.log 2>&1
result=$?
if [ -f game.log ]; then tail -45 game.log; fi
tail -24 boot.log
exit "$result"
