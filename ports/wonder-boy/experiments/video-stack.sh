#!/bin/bash
set -euo pipefail

PORT=/roms/ports/wonderboy
SAVE=$PORT/save
OUT=/tmp/wb-video-stack-20261203
INJECTOR=/tmp/wb-graphics-repro-inj-2.py
ES_WAS_ACTIVE=0
LAUNCHER_PID=

if [ -e "$OUT" ] || [ ! -f "$INJECTOR" ]; then
  echo "Saída existente ou injetor ausente; teste cancelado."
  exit 2
fi
if pgrep -x wonderboy >/dev/null; then
  echo "Wonder Boy já está rodando; teste cancelado."
  exit 3
fi
if systemctl is-active --quiet emulationstation; then
  ES_WAS_ACTIVE=1
else
  echo "EmulationStation não estava ativo; teste cancelado."
  exit 4
fi

mkdir -p "$OUT"
cp -a "$SAVE" "$OUT/save-before"
cp "$PORT/log.txt" "$OUT/log-before.txt" 2>/dev/null || true

capture() {
  local name=$1
  if sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 \
      -frames:v 1 -f rawvideo -pix_fmt rgb24 "$OUT/$name.rgb" 2>>"$OUT/capture.err"; then
    sudo chmod a+r "$OUT/$name.rgb"
    echo "captura: $name"
  else
    echo "falha na captura: $name"
  fi
}

restore() {
  local rc=$?
  trap - EXIT INT TERM
  set +e
  local p
  p=$(pgrep -x wonderboy 2>/dev/null || true)
  if [ -n "$p" ]; then
    kill -TERM "$p" 2>/dev/null
    sleep 2
    p=$(pgrep -x wonderboy 2>/dev/null || true)
    [ -z "$p" ] || kill -KILL "$p" 2>/dev/null
  fi
  [ -z "$LAUNCHER_PID" ] || wait "$LAUNCHER_PID" 2>/dev/null
  cp "$PORT/log.txt" "$OUT/log.txt" 2>/dev/null
  python3 - "$SAVE" "$OUT/save-before" <<'PY'
import shutil
import sys
from pathlib import Path

save, backup = map(Path, sys.argv[1:])
original = {
    p.relative_to(backup)
    for p in backup.rglob("*")
    if p.is_file() or p.is_symlink()
}
for p in save.rglob("*"):
    rel = p.relative_to(save)
    if (p.is_file() or p.is_symlink()) and rel not in original:
        p.unlink()
for rel in original:
    src, dst = backup / rel, save / rel
    dst.parent.mkdir(parents=True, exist_ok=True)
    if src.is_symlink():
        if dst.exists() or dst.is_symlink():
            dst.unlink()
        dst.symlink_to(src.readlink())
    else:
        shutil.copy2(src, dst)
PY
  if [ "$ES_WAS_ACTIVE" -eq 1 ]; then
    sudo systemctl start emulationstation
    sleep 3
    sudo amixer -q sset Master 30%
    sleep 3
    sudo amixer -q sset Master 30%
  fi
  echo "limpeza concluída; ES era ativo=$ES_WAS_ACTIVE; retorno=$rc"
  exit "$rc"
}
trap restore EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

sudo systemctl stop emulationstation
sleep 2
setsid nohup env WB_GLDEBUG=1 bash "/roms/ports/Wonder Boy.sh" \
  >"$OUT/launcher.out" 2>&1 </dev/null &
LAUNCHER_PID=$!

sleep 35
capture title-35
if pgrep -x wonderboy >/dev/null; then
  sudo python3 "$INJECTOR" 305
  sleep 3
  capture after-confirm-3
  sleep 5
  capture after-confirm-8
  game_pid=$(pgrep -x wonderboy)
  ps -L -p "$game_pid" -o pid,tid,pcpu,stat,wchan:32,comm
  sudo timeout 10 gdb -nx -batch -ex 'set debuginfod enabled off' -ex 'thread apply all bt 8' -p "$game_pid" >"$OUT/backtrace.txt" 2>&1 || true
  capture after-confirm-20
  sleep 20
  capture after-confirm-40
else
  echo "Wonder Boy não iniciou."
fi
