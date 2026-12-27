#!/bin/bash
# SDK ReXGlue (bd833a2 + patches/series) para o PC x86-64: dá a ferramenta rexglue do codegen.
set -e
cd ~/work/torchlight-recomp
CC=clang-21 CXX=clang++-21 nice tools/deps/build_sdk.sh ~/rexglue-sdk/out/install/linux-amd64 ~/work/rexsdk-host Release > ~/work/tl1-sdk-host.log 2>&1
echo FIM-HOST >> ~/work/tl1-sdk-host.log
