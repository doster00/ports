#!/bin/bash
zig version
ls -la ~/sw/nextos-t2 | head -30
find ~/sw/nextos-t2 -maxdepth 2 -newer ~/sw/keys -type f 2>/dev/null | head -20
S=~/nsmbw/sysroot-trixie-arm64
ls $S/usr/include/SDL2/SDL.h $S/usr/include/zlib.h $S/usr/include/EGL/egl.h $S/usr/include/GLES2/gl2.h 2>&1
ls $S/usr/lib/aarch64-linux-gnu/ | grep -E "libz|libEGL|libGLES|libc.so|libm.so|libpthread" | head
