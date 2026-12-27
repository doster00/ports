#!/bin/bash
# Shaders Unity 2022.3.56f1 do Minishoot (Switch) → SPIR-V (shader_split + spv_build). Saída em build/nvn (derivado do jogo: não distribuir).
# Cópia de chained-echoes/scripts/wsl/shaders-ce.sh. Uso: shaders.sh [spv]
set -euo pipefail
port=/mnt/d/Projetos/ports/minishootadventure; G=$port/gamedata/v393216; W=$port/build/nvn; mkdir -p $W
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export DM_GAME=010039F01FF3A000 DM_GAMES_DIR=$port/profiles
cd ~/sw/droidplay-core; PY=~/sw/venv-dm/bin/python
git rev-parse HEAD > $W/droidplay-commit.txt
if [ "${1:-}" != spv ]; then
  rm -rf $W/pkg; echo "== split"
  J=6 $PY dm/gfx/tools/shader_split.py $G/RomFS $G/ExeFS/main $W/pkg $W/map.tsv $W/facts.tsv $W/pairs.tsv $W/pso.tsv > $W/split.log 2>&1 || { tail -25 $W/split.log; exit 1; }
  tail -6 $W/split.log; du -sh $W/pkg
fi
echo "== spv_build"; rm -rf $W/spv
WORK=$W/tmp $PY dm/android/tools/spv_build.py $W/pkg $W/spv --xlate dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate.dll --facts $W/facts.tsv -j 6 > $W/spv.log 2>&1 || { tail -25 $W/spv.log; exit 1; }
grep -v '^progress' $W/spv.log | tail -8; ls $W/spv | wc -l; du -sh $W/spv
