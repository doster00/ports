#!/bin/bash
cd /mnt/d/Projetos/ports/chained-echoes/src/vkmemlog
SR="$HOME/nsmbw/sysroot-trixie-arm64"
clang --target=aarch64-linux-gnu --sysroot=$SR -O1 -fPIC -shared -Wl,-soname,libvulkan.so -o libvulkan.so vkmemlog.c -ldl -lpthread && file libvulkan.so
