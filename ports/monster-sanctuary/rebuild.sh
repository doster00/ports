#!/bin/bash
# Recompila ua_host, pmu e asmpatch do pmunity atualizado e reempacota (WSL)
set -eo pipefail
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/portmaster-unity
echo "== runtime"; ARCH=armhf runtime/build.sh > /tmp/ms-runtime.log 2>&1 || { tail -30 /tmp/ms-runtime.log; exit 1; }
echo "== pmu"; setup-rs/tools/build_pmu.sh tools/port/out/pmu > /tmp/ms-pmu.log 2>&1 || { tail -30 /tmp/ms-pmu.log; exit 1; }
echo "== asmpatch"; tools/asmpatch/build.sh > /tmp/ms-asm.log 2>&1 || { tail -30 /tmp/ms-asm.log; exit 1; }
ls -la runtime/host/out/ tools/port/out/pmu/ tools/asmpatch/out/linux-arm64/asmpatch
source ~/gk/venv/bin/activate
cd ~/gk/ports/monstersanctuary
PMUNITY=~/gk/portmaster-unity DONORS=/mnt/d/Projetos/ports/monster-sanctuary/donors PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
cp out/monstersanctuary.zip /mnt/d/Projetos/ports/monster-sanctuary/
