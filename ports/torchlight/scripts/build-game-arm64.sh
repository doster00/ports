#!/bin/bash
# Codegen (ferramenta rexglue do PC) + jogo linux-arm64-release cruzado p/ o RG43H (dArkOS trixie).
set -e
P=/mnt/d/Projetos/ports/torchlight1/scripts
cd ~/work/torchlight-recomp
python3 $P/game_kmsdrm_edit.py .
git diff -- src > /mnt/d/Projetos/ports/torchlight1/src/patches/torchlight-tl1-kmsdrm.patch
[ -d generated/default ] || ~/rexglue-sdk/out/install/linux-amd64/bin/rexglue codegen torchlight_manifest.toml
export PATH=/usr/lib/llvm-21/bin:$PATH
cmake --preset linux-arm64-release -DCMAKE_TOOLCHAIN_FILE=$P/aarch64-trixie.toolchain.cmake \
  -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21 \
  -DTORCHLIGHT_OGRE_INSTALL=$HOME/ogre14-arm64 \
  -DREXGLUE_HOST_TOOL=$HOME/rexglue-sdk/out/install/linux-amd64/bin/rexglue
nice cmake --build --preset linux-arm64-release -j8
cmake --install out/build/linux-arm64-release --prefix ~/work/tl1-install
file ~/work/tl1-install/bin/torchlight
