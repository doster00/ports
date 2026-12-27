#!/bin/bash
# OGRE 14.6 estática, GLES2 sobre EGL (alvo linux-gles do build_ogre.sh), cruzada p/ aarch64 + patch kmsdrm.
set -e
P=/mnt/d/Projetos/ports/torchlight1/scripts
python3 $P/ogre_kmsdrm_edit.py ~/work/tl1-ogre/ogre
git -C ~/work/tl1-ogre/ogre diff -- RenderSystems/GLSupport > /mnt/d/Projetos/ports/torchlight1/src/patches/ogre-tl1-kmsdrm-current-context.patch
cd ~/work/torchlight-recomp
export CMAKE_TOOLCHAIN_FILE=$P/aarch64-trixie.toolchain.cmake CC=clang-21 CXX=clang++-21
nice tools/deps/build_ogre.sh ~/ogre14-arm64 ~/work/tl1-ogre Release linux-gles
