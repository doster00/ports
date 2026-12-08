#!/bin/bash
set -euo pipefail
port=/mnt/d/Projetos/ports/chained-echoes
dump=/mnt/d/Projetos/ports/chained-echoes/gamedata/switch
export DM_GAMES_DIR="$port/profiles" DM_GAME=0100C510166F0000 DM_TARGET=android
cd ~/sw/droidplay-core
out="$port/build/nvn/patched"
mkdir -p "$out"
if [[ $# -eq 0 ]]; then set -- main subsdk0 sdk; fi
for module in "$@"; do
    if ! ~/sw/venv-dm/bin/python dm/tools/patch_nso.py "$dump/ExeFS/$module" "$out" "$module" > "$out/$module.log" 2>&1; then
        tail -n 25 "$out/$module.log"
        exit 1
    fi
    tail -n 2 "$out/$module.log"
done
