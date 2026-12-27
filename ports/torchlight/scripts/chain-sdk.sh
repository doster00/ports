#!/bin/bash
L=~/work/tl1-chain.log
{ bash /mnt/d/Projetos/ports/torchlight1/scripts/host-sdk-kmsdrm.sh && echo HOST-OK &&
  bash /mnt/d/Projetos/ports/torchlight1/scripts/build-sdk-arm64.sh && echo ARM64-OK &&
  bash /mnt/d/Projetos/ports/torchlight1/scripts/build-game-arm64.sh && echo GAME-OK; } > $L 2>&1
echo "FIM-CHAIN rc=$?" >> $L
