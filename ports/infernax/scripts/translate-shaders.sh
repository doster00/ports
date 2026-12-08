#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
work="$port/build/nvn"
repo=~/sw/droidplay-core
export DOTNET_ROOT="$HOME/.dotnet" PATH="$HOME/.dotnet:$PATH"
export DOTNET_CLI_TELEMETRY_OPTOUT=1
export DM_GAME=010039A016792000 DM_GAMES_DIR="$work/profiles"
cd "$repo"
WORK="$work/tmp" ~/sw/venv-dm/bin/python dm/android/tools/spv_build.py \
    "$work/pkg" "$work/spv" --xlate dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate.dll \
    --facts "$work/facts.tsv" -j 4 > "$work/shaders.log" 2>&1
tail -n 25 "$work/shaders.log"
printf '\nDroidPlay %s\n' "$(cat "$work/droidplay-commit.txt")"
