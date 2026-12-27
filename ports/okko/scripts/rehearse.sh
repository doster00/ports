#!/bin/bash
# Roda o setup do port no PC (contêiner arm64 via QEMU), como no aparelho; resultado em ~/gk/okko/rehearse/roms/ports/okko
# WSL: tr -d '\r' < /mnt/d/Projetos/ports/okko/scripts/rehearse.sh > /tmp/okr.sh && bash /tmp/okr.sh
set -e
W=~/gk/okko/rehearse
mkdir -p $W
cd ~/gk/portmaster-unity
export PM_7ZZ=~/com/ua-rust-ctx/7zzs.aarch64
export REHEARSE_MEM=1800m REHEARSE_NAME=okko-rehearse
time bash tools/port/rehearse.sh /mnt/d/Projetos/ports/okko/dist/okko.zip ~/gk/okko/game $W > $W/rehearse.log 2>&1
echo "exit=$?"
tail -30 $W/rehearse.log
ls -la $W/roms/ports/okko | head -40
