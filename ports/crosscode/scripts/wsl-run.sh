#!/bin/bash
# Run CrossCode on the x64 pmjs build in WSL for a fixed time, under Xvfb.
# usage: wsl-run.sh <seconds> <run name> [VAR=value ...]
set -u
SECS=$1 NAME=$2; shift 2
BASE=$HOME/crosscode
PORT=$(cd "$(dirname "$0")/.." && pwd)
RUN=$BASE/runs/$NAME
rm -rf "$RUN"; mkdir -p "$RUN/save"
python3 "$PORT/scripts/build-bootstrap.py" "$BASE/pmjs" "$RUN/bootstrap.js" || exit 1
ADDON=$(find "$BASE/pmjs/build/dev" -name '*.node' | head -1)
NODE=$BASE/pmjs/.cache/linux-x64/node/bin/node
export SDL_AUDIODRIVER=dummy CC_MEASURE=${CC_MEASURE:-5} CC_SHOT_DIR=$RUN CC_GL_ADDON=$BASE/ccgl/x86_64/ccgl.node
for pair in "$@"; do export "$pair"; done
timeout -k 5 "$SECS" xvfb-run -a -s "-screen 0 640x480x24" \
  "$NODE" "$BASE/pmjs/runner/cli.cjs" --addon "$ADDON" --game-root "$BASE/game/assets" \
  --bootstrap "$RUN/bootstrap.js" --save-root "$RUN/save" --title CrossCode \
  --width 568 --height 320 --asset-preparation off >"$RUN/log.txt" 2>&1
echo "exit=$? log=$RUN/log.txt"
find "$RUN" -name 'shot-*.png'
