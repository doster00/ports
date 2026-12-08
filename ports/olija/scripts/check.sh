#!/bin/bash
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet"
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
G=~/gk/olija/game
if [ ! -f "$G/Olija_Data/globalgamemanagers" ]; then
  mkdir -p ~/gk/olija; rm -rf "$G"
  cp -r "/mnt/c/Program Files (x86)/Steam/steamapps/common/Olija" "$G"
fi
du -sh $G
~/gk/target-pmu-host/release/pmu port check "$G" 2>&1 | tee /mnt/d/Projetos/ports/olija/port-check.txt
