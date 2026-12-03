#!/bin/bash
# Etapa (a): compila sm3gles (fonte em ports/re1-hd/src/gfx) em ~/re1-hd-work/gfx e testa em alguns shaders
set -u
LOG=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-a.log
exec > >(tee -a $LOG) 2>&1
echo "=== build $(date '+%F %T')"
G=~/re1-hd-work/gfx; T=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party
W=~/re1-hd-work/RE1-Remake-Recomp/framework/win32
cp /mnt/d/Projetos/ports/re1-hd/src/gfx/sm3gles.cpp /mnt/d/Projetos/ports/re1-hd/src/gfx/sm3gles.h $G/
cp $W/runtime/sm3msl.h $G/
clang++ -std=c++17 -O2 -I$G -I$T/dxbc-spirv -I$T/dxbc-spirv/submodules/spirv_headers/include -I$T/spirv-cross \
  $G/sm3gles.cpp $G/build/dxbc-spirv/libdxbc_spv.a $G/build/spirv-cross/libspirv-cross-glsl.a $G/build/spirv-cross/libspirv-cross-core.a \
  -o $G/sm3gles || exit 1
ls -la $G/sm3gles
rm -rf $G/try; mkdir -p $G/try
SM3GLES_DEBUG=1 SM3GLES_SPV=$G/try $G/sm3gles $G/try $(ls $G/bin/vs_*.bin | head -3) $(ls $G/bin/ps_*.bin | head -3)
for f in $G/try/*.vert $G/try/*.frag; do echo "== $f"; glslangValidator $f | tail -5; done
