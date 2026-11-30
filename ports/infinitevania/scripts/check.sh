#!/bin/bash
# Copia o jogo da Steam para o WSL e roda pmu port check (saída em port-check.txt).
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet"
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
G=~/gk/infinitevania/game
mkdir -p $G
rsync -a --delete --exclude Infinitevania_BurstDebugInformation_DoNotShip \
  "/mnt/c/Program Files (x86)/Steam/steamapps/common/infinitevania/" $G/
echo "copia: $(du -sh $G | cut -f1)"
~/gk/target-pmu-host/release/pmu port check "$G" > /mnt/d/Projetos/ports/infinitevania/port-check.txt 2>&1 || echo "check saiu com $?"
cat /mnt/d/Projetos/ports/infinitevania/port-check.txt
