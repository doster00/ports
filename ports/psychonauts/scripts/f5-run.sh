#!/bin/bash
# f5-run.sh SAIDA SEGUNDOS CENARIO [VAR=valor ...]
# Roda o binário linux-arm64 (plataforma Linux handheld + host GLES) sob qemu-aarch64 com o Mesa arm64
# do sysroot em X11 (WSLg), janela 640x480 oculta, com a entrada do cenário manifests/scenarios/CENARIO.json.
# BIN=... troca o binário (padrão build/linux/v1/psychonauts.aarch64). Logs do programa em SAIDA/logs.
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
S=${A64_SYSROOT:-$HOME/work/sysroot-trixie-arm64-psy}
B=${BIN:-$W/build/linux/v1/psychonauts.aarch64}
OUT=$W/build/runs/$1; SECS=$2; SCEN=$3; shift 3
rm -rf "$OUT"; mkdir -p "$OUT/frames"  # userdata/ nasce no 1.º uso com o marcador .nx-owner (pasta vazia pré-criada é recusada)
sha256sum "$B"
read -r IN PAD MOUSE < <(python3 - "$SCEN" <<'PY'
import json,sys
s=json.load(open("manifests/scenarios/%s.json"%sys.argv[1]))
print(s.get("input") or "-", s.get("pad") or "-", s.get("mouse") or "-")
PY
)
ENVS=(PSYNX_PORT_DIR=$OUT PSYCHONAUTS_GAME_DIR=$W/game PSYCHONAUTS_USERDATA_ROOT=$OUT/userdata
  QEMU_LD_PREFIX=$S LD_LIBRARY_PATH=$S/usr/lib/aarch64-linux-gnu:$S/lib/aarch64-linux-gnu
  LIBGL_ALWAYS_SOFTWARE=1 PSYNX_SDL_VIDEODRIVER=x11 PSYNX_WINDOW_SIZE=640x480 PSYCHONAUTS_WINDOW_HIDDEN=1
  PSYNX_NO_AFFINITY=1 PSYNX_REAL_CLOCK=0 PSYNX_PRESENT_LOG=100 PSYNX_SHADER_CHECK=1
  PSYNX_FRAME_DIR=$OUT/frames PSYNX_FRAME_LIMIT=0 PSYNX_FRAME_EVERY=${FRAME_EVERY:-250} PSYNX_SOUND_OUTPUT=0)
[ "$IN" != - ] && ENVS+=(PSYNX_INPUT_SCRIPT=$IN)
[ "$PAD" != - ] && ENVS+=(PSYNX_PAD_SCRIPT=$PAD)
[ "$MOUSE" != - ] && ENVS+=(PSYNX_MOUSE_SCRIPT=$MOUSE)
printf '%s\n' "${ENVS[@]}" "$@" > "$OUT/env.txt"
T0=$(date +%s)
cd "$OUT"
env "${ENVS[@]}" "$@" /usr/bin/time -v -o "$OUT/time.txt" timeout -s TERM -k 20 $SECS qemu-aarch64 "$B" < /dev/null > "$OUT/qemu-out.txt" 2>&1
echo "rc=$? em $(( $(date +%s)-T0 )) s"
grep -E "Maximum resident|Elapsed" "$OUT/time.txt"
grep -E "graphics:|platform:|shader check|refuse|stop|error|fail" "$OUT/logs/psychonauts.log" | grep -v "^  host" | head -40
echo "--- fim do log"; tail -8 "$OUT/logs/psychonauts.log"
echo "--- stage"; tail -3 "$OUT/logs/stage.txt" 2>/dev/null
ls "$OUT/frames" | wc -l; ls "$OUT/frames" | tail -3
