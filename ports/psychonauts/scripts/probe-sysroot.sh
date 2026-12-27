#!/bin/bash
S=$HOME/work/sysroot-trixie-arm64
ls $S/usr/lib/aarch64-linux-gnu | grep -iE "sdl|avcodec|openal|libGL|libEGL|libc.so|libstdc" | head -30
ls $S/usr/include | grep -i sdl
ls ~/work | head -30
command -v mmdebstrap
