#!/bin/bash
set -euo pipefail
port=/mnt/d/Projetos/ports/absolum
work="$port/build/nvn"
export DOTNET_ROOT="$HOME/.dotnet" PATH="$HOME/.dotnet:$PATH" DOTNET_CLI_TELEMETRY_OPTOUT=1
export DM_GAMES_DIR="$port/profiles" DM_GAME=0100A83022A22000
cd ~/sw/droidplay-core
WORK="$work/work" ~/sw/venv-dm/bin/python dm/android/tools/spv_build.py "$work/pkg" "$work/spv" \
    --xlate dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate.dll --facts "$work/facts.tsv" -j 4 > "$work/spv.log" 2>&1
