#!/bin/bash
# SDK ReXGlue bd833a2 + patches/series + ajuste kmsdrm, cruzado p/ aarch64 (sysroot trixie), Release.
set -e
P=/mnt/d/Projetos/ports/torchlight1/scripts
R=~/work/torchlight-recomp
W=~/work/rexsdk-arm64; SRC=$W/rexglue-sdk
PREFIX=~/rexglue-sdk/out/install/linux-arm64
HOSTTOOL=~/rexglue-sdk/out/install/linux-amd64/bin/rexglue
mkdir -p $W
# copia o checkout do SDK do PC (submódulos já baixados); checkout/clean/submodule --force o deixam limpo
[ -d $SRC/.git ] || rsync -a --exclude /out ~/work/rexsdk-host/rexglue-sdk/ $SRC/
git -C $SRC checkout --quiet --force bd833a2
git -C $SRC clean -fdxq -e out
git -C $SRC submodule update --init --recursive --force --quiet
grep -vE '^(#|$)' $R/patches/series | while read -r patch kind; do
  [ "${kind:-}" = windows ] && continue
  git -C $SRC apply $R/patches/$patch
done
python3 $P/sdk_kmsdrm_edit.py $SRC
git -C $SRC diff -- src/ui/window_sdl.cpp thirdparty/CMakeLists.txt > /mnt/d/Projetos/ports/torchlight1/src/patches/rexglue-tl1-kmsdrm.patch || true
cd $SRC
cmake --preset linux-arm64 -DCMAKE_TOOLCHAIN_FILE=$P/aarch64-trixie.toolchain.cmake \
  -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21 \
  -DCMAKE_CONFIGURATION_TYPES=Release -DCMAKE_DEFAULT_BUILD_TYPE=Release \
  -DCMAKE_CROSS_CONFIGS=Release -DCMAKE_DEFAULT_CONFIGS=Release \
  -DCMAKE_INSTALL_PREFIX=$PREFIX -DREXGLUE_REGISTER_PACKAGE=OFF -DREXGLUE_HOST_TOOL=$HOSTTOOL
nice cmake --build out/build/linux-arm64 --target install --parallel
echo "SDK arm64 em $PREFIX"
