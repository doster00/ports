#!/bin/bash
# Shaders do Animal Well 1.0.10 → SPIR-V para o replay Vulkan: shader_split.py (do main) → spv_build.py (dmsh_xlate + spv_android). Saída ~/sw/aw-spv (dados derivados do jogo: não distribuir).
set -e
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1 DM_GAME=010020D01AD24000
cd ~/sw/droidplay-core
PY=~/sw/venv-dm/bin/python
G=/mnt/d/Projetos/ports/animal-well/gamedata/switch/v655360
W=~/sw/aw-shaders; rm -rf $W; mkdir -p $W/romfs $W/work
echo "== split"
$PY dm/gfx/tools/shader_split.py $W/romfs $G/ExeFS/main $W/pkg $W/map.tsv $W/facts.tsv $W/pairs.tsv $W/pso.tsv > $W/split.log 2>&1 || { tail -20 $W/split.log; exit 1; }
tail -5 $W/split.log; ls $W/pkg | head; du -sh $W/pkg
echo "== spv_build"
rm -rf ~/sw/aw-spv
WORK=$W/work $PY dm/android/tools/spv_build.py $W/pkg ~/sw/aw-spv --xlate dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate.dll --facts dm/games/010020D01AD24000/shader_facts.tsv -j 4 > $W/spv.log 2>&1 || { tail -25 $W/spv.log; exit 1; }
grep -v '^progress' $W/spv.log | tail -8
ls ~/sw/aw-spv | wc -l; du -sh ~/sw/aw-spv
