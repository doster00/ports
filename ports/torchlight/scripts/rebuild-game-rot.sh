#!/bin/bash
# Só o jogo (não reinstala a OGRE, senão recompila todo o código gerado)
set -e
P=/mnt/d/Projetos/ports/torchlight1
python3 $P/scripts/game_rot_edit.py ~/work/torchlight-recomp
cd ~/work/torchlight-recomp
git diff -- src/platform/platform_sdl.cpp src/torchlight_app.h > $P/src/patches/torchlight-tl1-rotate.patch
export PATH=/usr/lib/llvm-21/bin:$PATH
nice cmake --build --preset linux-arm64-release -j8 2>&1 | grep -E "error|Linking|^\[[0-9]+/[0-9]+\]" | tail -5
cmake --install out/build/linux-arm64-release --prefix ~/work/tl1-install > /dev/null
sha256sum ~/work/tl1-install/bin/torchlight; cp ~/work/tl1-install/bin/torchlight $P/build/rot/torchlight && echo BUILD-OK
