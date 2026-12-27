#!/bin/bash
set -e
P=/mnt/d/Projetos/ports/torchlight1/scripts
O=~/work/tl1-ogre/ogre/RenderSystems/GLSupport/include/EGL/OgreEGLSupport.h
sed -i 's/void adoptGLDisplay(EGLDisplay d) { mGLDisplay = d; }/void adoptGLDisplay(EGLDisplay d) { mGLDisplay = d; initialiseExtensions(); }/' $O
python3 $P/ogre_kmsdrm_edit.py ~/work/tl1-ogre/ogre
grep -c TL1 ~/work/tl1-ogre/ogre/RenderSystems/GLSupport/src/EGL/OgreEGLSupport.cpp
git -C ~/work/tl1-ogre/ogre diff -- RenderSystems/GLSupport > /mnt/d/Projetos/ports/torchlight1/src/patches/ogre-tl1-kmsdrm-current-context.patch
cmake --build ~/work/tl1-ogre/build --parallel | tail -1 && cmake --install ~/work/tl1-ogre/build > /dev/null
cd ~/work/torchlight-recomp && export PATH=/usr/lib/llvm-21/bin:$PATH
nice cmake --build --preset linux-arm64-release -j8 | tail -1
cmake --install out/build/linux-arm64-release --prefix ~/work/tl1-install > /dev/null
cd ~/work && tar -czf ~/AppData/Local/Temp/claude/s/947603468215/scratchpad/tl1-install.tgz -C tl1-install . && echo PKG-OK
