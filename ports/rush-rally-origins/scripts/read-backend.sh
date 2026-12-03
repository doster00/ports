#!/bin/bash
p=/home/usuario/rush-rally-origins-work/framework/ports/rushrallyorigins
sed -n '1,220p' "$p/src/so_util.c"
sed -n '220,380p' "$p/src/so_util.c"
find /home/usuario/nsmbw/sysroot-trixie-arm64/usr -name 'libSDL2*' -o -name 'libGLESv2*' -o -name 'libz.so*'
command -v clang
command -v qemu-aarch64
