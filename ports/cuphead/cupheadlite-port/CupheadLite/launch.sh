#!/bin/bash
set -u
PORT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 1
cd -- "$PORT_DIR" || exit 1
if [ "${CHL_DISPLAY_LOCK_HELD:-0}" != 1 ]; then exec 9>/tmp/ports-android-display.lock; flock -n 9 || exit 3; fi
exec >launch.log 2>&1
date -Is
REPORT=${CHL_REPORT:-$PWD/reports}
mkdir -p "$REPORT" reports home userdata
bash ./zram-session.sh start "$REPORT" || echo "[chl] zram opcional indisponivel"
game_pid=
memory_watch=
finish(){
 result=$?; trap - EXIT
 if [[ -n $memory_watch ]];then kill "$memory_watch" 2>/dev/null || true;wait "$memory_watch" 2>/dev/null || true;fi
 if [[ -n $game_pid ]] && kill -0 "$game_pid" 2>/dev/null;then
  kill -TERM "$game_pid" 2>/dev/null || true
  for i in {1..10};do kill -0 "$game_pid" 2>/dev/null || break;sleep .2;done
  kill -KILL "$game_pid" 2>/dev/null || true;wait "$game_pid" 2>/dev/null || true
 fi
 bash ./zram-session.sh stop "$REPORT" || true
 exit "$result"
}
trap finish EXIT
trap 'exit 143' TERM INT

[ -f game/www/index.html ] || { echo "[chl] faltando game/www: rode 'python3 setup.py' primeiro"; exit 7; }
python3 -c "import importlib.util as u,sys; sys.exit(0 if u.find_spec(\"PyQt6.QtWebEngineWidgets\") else 1)" || { echo "[chl] PyQt6 WebEngine nao instalado: rode install-engine.sh"; exit 8; }

# O jogo e 16:9. Tela do RG52mini: 1280x720 logico (painel fisico 720x1280 vertical, rotacionado).
export CHL_RES=${CHL_RES:-1280x720}
export CHL_PORT=${CHL_PORT:-8765}
export HOME="$PWD/home" XDG_CONFIG_HOME="$PWD/home/.config" XDG_DATA_HOME="$PWD/home/.local/share" XDG_CACHE_HOME="$PWD/home/.cache"
export SDL_GAMECONTROLLERCONFIG_FILE="$PORT_DIR/controls/gamecontrollerdb.txt"
export CHL_REPORT="$REPORT"

./run-native.sh &
game_pid=$!
printf '%s\n' "$game_pid" >"$REPORT/game.pid"
python3 ./memory-watch.py "$game_pid" &
memory_watch=$!
wait "$game_pid"
result=$?
printf '%s\n' "$result" >"$REPORT/exit-code"
game_pid=
kill "$memory_watch" 2>/dev/null || true
wait "$memory_watch" 2>/dev/null || true
exit "$result"
