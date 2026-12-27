#!/bin/bash
# TL1 rotate: aplica ogre_rot_edit.py, recompila OGRE + jogo e empacota (guarda a instalação anterior)
set -e
P=/mnt/d/Projetos/ports/torchlight1
[ -d ~/work/tl1-install.before-rot ] || cp -a ~/work/tl1-install ~/work/tl1-install.before-rot
python3 $P/scripts/ogre_rot_edit.py ~/work/tl1-ogre/ogre
git -C ~/work/tl1-ogre/ogre diff -- RenderSystems/GLSupport > $P/src/patches/ogre-tl1-kmsdrm-current-context.patch
git -C ~/work/tl1-ogre/ogre diff -- RenderSystems/GLES2/src/glesw.c > $P/src/patches/ogre-tl1-rotate-glesw.patch
cmake --build ~/work/tl1-ogre/build --parallel 2>&1 | grep -E "error|warning: .*tl1|^\[100" | head -30
cmake --install ~/work/tl1-ogre/build > /dev/null
cd ~/work/torchlight-recomp && export PATH=/usr/lib/llvm-21/bin:$PATH
nice cmake --build --preset linux-arm64-release -j8 2>&1 | grep -E "error|undefined" | head -20
cmake --install out/build/linux-arm64-release --prefix ~/work/tl1-install > /dev/null
strings ~/work/tl1-install/bin/torchlight | grep -c "tl1rot\]" 
sha256sum ~/work/tl1-install/bin/torchlight ~/work/tl1-install.before-rot/bin/torchlight
mkdir -p $P/build/rot && cp ~/work/tl1-install/bin/torchlight $P/build/rot/torchlight && echo BUILD-OK
