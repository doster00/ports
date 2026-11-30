#!/bin/bash
# Compila o vgx (galaxy-vita) sozinho para aarch64, prioridade baixa, 3 jobs
set -u
S=$HOME/nsmbw/sysroot-trixie-arm64
V=$HOME/nsmbw/src/galaxy-vita/platform/vgx
O=$HOME/nsmbw/vgx-a64
mkdir -p $O/obj
ls -d $S/usr/include/GLES2 $S/usr/include/EGL $S/usr/include/GLES3
cd $O
SRCS="$(ls $V/src/*.cpp | grep -v backend_null) $V/host/vgx_host_egl.cpp"
echo "$SRCS" | wc -w
printf '%s\n' $SRCS | nice -n 19 xargs -P3 -I{} sh -c 'f={}; b=$(basename $f .cpp); $HOME/nsmbw/cross/bin/aarch64-clang++ -std=c++20 -O2 -fno-exceptions -fno-rtti -fPIC -Wall -Wno-unused-function -I'"$V"'/src -I'"$V"'/third_party -c $f -o obj/$b.o 2> obj/$b.err || echo "FALHOU $b"'
ls obj/*.o | wc -l
for e in obj/*.err; do [ -s $e ] && { echo "== $e"; grep -m5 "error" $e; }; done
llvm-ar rcs libvgx.a obj/*.o 2>/dev/null || /usr/lib/llvm-*/bin/llvm-ar rcs libvgx.a obj/*.o
ls -la libvgx.a
