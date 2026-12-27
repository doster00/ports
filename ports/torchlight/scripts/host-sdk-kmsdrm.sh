#!/bin/bash
# SDK do PC: checkout com patches/series já aplicado por build_sdk.sh; + ajuste TL1 (kmsdrm, sem XTest) e build.
set -e
SRC=~/work/rexsdk-host/rexglue-sdk
python3 /mnt/d/Projetos/ports/torchlight1/scripts/sdk_kmsdrm_edit.py $SRC
cd $SRC
cmake --preset linux-amd64 -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21 \
  -DCMAKE_CONFIGURATION_TYPES=Release -DCMAKE_DEFAULT_BUILD_TYPE=Release \
  -DCMAKE_CROSS_CONFIGS=Release -DCMAKE_DEFAULT_CONFIGS=Release \
  -DCMAKE_INSTALL_PREFIX=$HOME/rexglue-sdk/out/install/linux-amd64 -DREXGLUE_REGISTER_PACKAGE=OFF
nice cmake --build out/build/linux-amd64 --target install --parallel
