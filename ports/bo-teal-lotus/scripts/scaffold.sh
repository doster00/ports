#!/usr/bin/env bash
set -euo pipefail
dest=/mnt/d/Projetos/ports/bo-teal-lotus
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
export PMUNITY_REPO="$HOME/gk/pmu-armhf"
export PMU_TPK="$(find "$HOME/gk/venv" -name lzma.tpk -print -quit)"
pmu="$HOME/gk/target-pmu-lastarmhf/release/pmu"
work="$HOME/gk/bo-teal-lotus"
mkdir -p "$work/game"
rsync -rt "$dest/gamedata/Bo_Data" "$dest/gamedata/Bo.exe" "$dest/gamedata/UnityPlayer.dll" "$work/game/"
cd "$work"
"$pmu" port new boteallotus --route android --title "Bo - Path of the Teal Lotus" --data "$work/game"
