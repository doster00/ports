#!/bin/bash
# asmpatch novo + pacote com ua_host novo e pmu local de 18/11 (ua-rust indisponivel) (WSL)
set -eo pipefail
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/portmaster-unity
echo "== asmpatch"; tools/asmpatch/build.sh > /tmp/ms-asm.log 2>&1 || { tail -30 /tmp/ms-asm.log; exit 1; }
ls -la --time-style=+%F_%R runtime/host/out/ua_host tools/port/out/pmu/pmu tools/asmpatch/out/linux-arm64/asmpatch
source ~/gk/venv/bin/activate
cd ~/gk/ports/monstersanctuary
PMUNITY=~/gk/portmaster-unity DONORS=/mnt/d/Projetos/ports/monster-sanctuary/donors PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
cp out/monstersanctuary.zip /mnt/d/Projetos/ports/monster-sanctuary/
