#!/bin/bash
# Shaders Unity 2020.3.36f1 do No Place for Bravery → SPIR-V (shader_split + spv_build). Saída em build/nvn (derivado do jogo: não distribuir).
set -euo pipefail
port=/mnt/d/Projetos/ports/noplaceforbravery; G=$port/gamedata/switch; W=$port/build/nvn
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export DM_GAME=0100410016E82000 DM_GAMES_DIR=$port/profiles
cd ~/sw/droidplay-core; PY=~/sw/venv-dm/bin/python
git rev-parse HEAD > $W/droidplay-commit.txt
if [ "${1:-}" != spv ]; then
  rm -rf $W/pkg; echo "== split"
  J=4 $PY dm/gfx/tools/shader_split.py $G/romfs $G/ExeFS/main $W/pkg $W/map.tsv $W/facts.tsv $W/pairs.tsv $W/pso.tsv > $W/split.log 2>&1 || { tail -25 $W/split.log; exit 1; }
  tail -6 $W/split.log; du -sh $W/pkg
fi
echo "== spv_build"; rm -rf $W/spv
WORK=$W/tmp $PY dm/android/tools/spv_build.py $W/pkg $W/spv --xlate dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate.dll --facts $W/facts.tsv -j 4 > $W/spv.log 2>&1 || { tail -25 $W/spv.log; exit 1; }
grep -v '^progress' $W/spv.log | tail -8; ls $W/spv | wc -l; du -sh $W/spv
