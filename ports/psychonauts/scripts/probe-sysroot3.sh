#!/bin/bash
S=$HOME/work/sysroot-trixie-arm64-psy
export PKG_CONFIG_SYSROOT_DIR=$S PKG_CONFIG_LIBDIR=$S/usr/lib/aarch64-linux-gnu/pkgconfig:$S/usr/share/pkgconfig PKG_CONFIG_PATH=
pkg-config --cflags --libs sdl2; pkg-config --cflags --libs libavformat libavcodec libavutil
ls $S/usr/lib/aarch64-linux-gnu/libGL.so* $S/usr/include/GL 2>&1 | head -5
ls $S/usr/lib/gcc/aarch64-linux-gnu/
clang --version | head -1; aarch64-linux-gnu-gcc --version | head -1
ls /usr/aarch64-linux-gnu/lib/libc.so.6 && strings /usr/aarch64-linux-gnu/lib/libc.so.6 | grep -m1 "GNU C Library"
