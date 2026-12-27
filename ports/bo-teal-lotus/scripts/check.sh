#!/usr/bin/env bash
set -euo pipefail
dest=/mnt/d/Projetos/ports/bo-teal-lotus
export PMUNITY_REPO="$HOME/gk/portmaster-unity"
export PMU_TPK="$(find "$HOME/gk/venv" -name lzma.tpk -print -quit)"
cd "$dest"
file gamedata/Bo.exe gamedata/UnityPlayer.dll
strings gamedata/Bo_Data/globalgamemanagers | grep -m1 -E '^(20[0-9]{2}|6000)\.[0-9]+\.[0-9]+[fp][0-9]+$' || true
"$HOME/gk/target-pmu-host/release/pmu" port check gamedata
