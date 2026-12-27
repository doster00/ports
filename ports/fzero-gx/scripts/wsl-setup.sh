#!/bin/bash
set -e
mkdir -p ~/fzerogx && cd ~/fzerogx
if [ ! -d src ]; then git clone -q /mnt/d/Projetos/ports/fzerogx/src src && cd src && git submodule update --init -q --reference /mnt/d/Projetos/ports/fzerogx/src/third_party/fzero-gx-decomp 2>/dev/null || (cd ~/fzerogx/src && git -c protocol.file.allow=always submodule update --init); fi
cd ~/fzerogx/src; git log -1 --format=%h; ls third_party/fzero-gx-decomp | head -3
for t in gcc clang ninja python3 meson pkg-config aarch64-linux-gnu-gcc; do printf "%s: " $t; command -v $t || echo FALTA; done
pkg-config --modversion sdl2 egl glesv2 2>&1
