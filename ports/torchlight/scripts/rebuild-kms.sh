#!/bin/bash
# reaplica o ajuste corrigido no SDK arm64 e recompila SDK + jogo (incremental)
set -e
P=/mnt/d/Projetos/ports/torchlight1/scripts
python3 $P/sdk_kmsdrm_edit.py ~/work/rexsdk-arm64/rexglue-sdk

git -C ~/work/rexsdk-arm64/rexglue-sdk diff -- src/ui/window_sdl.cpp thirdparty/CMakeLists.txt src/kernel/xam/xam_ui.cpp > /mnt/d/Projetos/ports/torchlight1/src/patches/rexglue-tl1-kmsdrm.patch
cd ~/work/rexsdk-arm64/rexglue-sdk
cmake out/build/linux-arm64 > /dev/null
grep -E '^SDL_KMSDRM:' out/build/linux-arm64/CMakeCache.txt
nice cmake --build out/build/linux-arm64 --config Release --target install --parallel | tail -2
cd ~/work/torchlight-recomp && export PATH=/usr/lib/llvm-21/bin:$PATH
nice cmake --build --preset linux-arm64-release -j8 | tail -2
cmake --install out/build/linux-arm64-release --prefix ~/work/tl1-install > /dev/null
strings ~/work/tl1-install/lib/librexruntime.so | grep -c TL1_KEYBOARD_TEXT
cd ~/work && tar -czf ~/AppData/Local/Temp/claude/s/947603468215/scratchpad/tl1-install.tgz -C tl1-install . && echo PKG-OK
