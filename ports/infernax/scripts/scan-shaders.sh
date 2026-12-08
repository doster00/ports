#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
dump=${DOWNLOADS:-/mnt/c/Downloads}/inf_out
repo=~/sw/droidplay-core
work="$port/build/nvn"
game=010039A016792000
mkdir -p "$work/profiles/$game" "$work/pkg"
export DM_GAME="$game" DM_GAMES_DIR="$work/profiles"
profile="$DM_GAMES_DIR/$game/game.tsv"
if ! grep -q $'^modules\t' "$profile" 2>/dev/null; then
    printf 'name\tInfernax\nprogram_id\t%s\nshader_groups\t/=romfs\nshader_note\tSwitch v327680\n' \
        "$game" > "$profile"
fi
cd "$repo"
git rev-parse HEAD > "$work/droidplay-commit.txt"
sha256sum dm/gfx/tools/shader_split.py dm/gfx/tools/unityfs.py > "$work/tool-hashes.txt"
J=4 ~/sw/venv-dm/bin/python dm/gfx/tools/shader_split.py \
    "$dump/romfs" "$dump/exefs/main" "$work/pkg" "$work/map.tsv" \
    "$work/facts.tsv" "$work/pairs.tsv" "$work/pso.tsv" > "$work/split.log" 2>&1
tail -n 20 "$work/split.log"
printf '\nDroidPlay %s\n' "$(cat "$work/droidplay-commit.txt")"
