#!/usr/bin/env bash
set -eu

if [ "$#" -ne 2 ] || [ ! -x "$1" ] || [ ! -f "$2/default.xex" ] || [ ! -f "$2/default.xexp" ] || [ ! -f "$2/Data/pack0.dzip" ]; then
  echo "Uso: $0 <executável tw2de> <pasta assets com XEX, XEXP e Data/pack0.dzip>" >&2
  exit 2
fi
binary=$(realpath -- "$1")
assets=$(realpath -- "$2")
run=$(mktemp -d "$HOME/tw2de-boot.XXXXXX")
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
ulimit -c 0
cd "$run"
printf 'Relatório: %s\n' "$run"
ldd "$binary" > libraries.txt 2>&1
if grep -q 'not found' libraries.txt; then
  cat libraries.txt >&2
  exit 1
fi

free -k > memory-before.txt
set +e
python3 - timeout -k 5s 120s "$binary" \
  --game_data_root "$assets" --update_data_root "$assets" --user_data_root "$run/user" \
  --cache_root "$run/cache" --vfs_path_index "$run/vfs-index.bin" \
  --log_file "$run/game.log" --log_diagnostics > boot.log 2>&1 <<'PY'
import resource
import subprocess
import sys

result = subprocess.run(sys.argv[1:], stdin=subprocess.DEVNULL)
print("Peak child RSS (KiB):", resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss)
print("Exit status:", result.returncode)
sys.exit(result.returncode if result.returncode >= 0 else 128 - result.returncode)
PY
result=$?
free -k > memory-after.txt
if [ -f game.log ]; then tail -45 game.log; fi
tail -24 boot.log
exit "$result"
