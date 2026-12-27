#!/usr/bin/env bash
set -euo pipefail
dest=/mnt/d/Projetos/ports/bo-teal-lotus
work="$HOME/gk/bo-teal-lotus"
port="$work/boteallotus"
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
export PMUNITY_REPO="$HOME/gk/pmu-armhf"
export PMU_TPK="$(find "$HOME/gk/venv" -name lzma.tpk -print -quit)"
mkdir -p "$port/hooks"
cp "$dest/port.toml" "$dest/README-LEIAME.txt" "$dest/changelog.txt" "$port/"
cp "$dest/scripts/post_install.sh" "$port/hooks/"
cd "$work"
"$HOME/gk/target-pmu-lastarmhf/release/pmu" port new boteallotus --data "$work/game"
bash -n "$port/Bo - Path of the Teal Lotus.sh" "$port/hooks/post_install.sh"
