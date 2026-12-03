#!/bin/bash
# Etapa (a): extrai os .arc de nativePC/sa/DX9, tira os .bin e compila libdxbc_spv.a + spirv-cross (glsl/core), -j2.
set -u
LOG=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-a.log
exec > >(tee -a $LOG) 2>&1
echo "=== prep $(date '+%F %T')"
G=~/re1-hd-work/gfx; mkdir -p $G/arc $G/bin $G/build/dxbc-spirv $G/build/spirv-cross
T=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party
SETUP="/mnt/c/Users/usuario/Downloads/resident_evil_hd_remaster_85280/setup_resident_evil_hd_remaster_1.0_gog_(85280).exe"
# 1. .arc
if [ ! -f $G/arc/nativePC/sa/DX9/Game.arc ]; then
  innoextract -e -q -I nativePC/sa/DX9 -d $G/arc "$SETUP" 2>&1 | tail -3
fi
find $G/arc -name '*.arc' -exec ls -la {} \;
# 2. .bin
python3 -I ~/re1-hd-work/RE1-Remake-Recomp/tools/arc_shaders.py $G/arc/nativePC/sa/DX9 $G/bin
echo "bin: $(ls $G/bin | wc -l) (vs $(ls $G/bin | grep -c ^vs_), ps $(ls $G/bin | grep -c ^ps_))"
# 3. dxbc-spirv sem meson (fontes do meson.build: ir + util + sm3 + spirv)
D=$T/dxbc-spirv; O=$G/build/dxbc-spirv
if [ ! -f $O/libdxbc_spv.a ]; then
  t0=$(date +%s)
  SRCS=$(cd $D && ls ir/*.cpp ir/passes/*.cpp util/util_float16.cpp util/util_log.cpp util/util_md5.cpp util/util_swizzle.cpp sm3/*.cpp spirv/spirv_builder.cpp spirv/spirv_mapping.cpp)
  echo "$SRCS" | xargs -P2 -I{} sh -c 'mkdir -p "$(dirname "'$O'/{}")"; clang++ -std=c++17 -O2 -DDXBC_SPV_ENABLE_SM3 -DDXBC_SPV_ENABLE_SPIRV -I'$D' -I'$D'/submodules/spirv_headers/include -c "'$D'/{}" -o "'$O'/{}.o" || echo "ERRO {}"'
  ar rcs $O/libdxbc_spv.a $(find $O -name '*.o')
  echo "libdxbc_spv.a: $(( $(date +%s) - t0 )) s"
fi
ls -la $O/libdxbc_spv.a
# 4. spirv-cross
C=$G/build/spirv-cross
if [ ! -f $C/libspirv-cross-glsl.a ]; then
  t0=$(date +%s)
  cmake -S $T/spirv-cross -B $C -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPIRV_CROSS_ENABLE_TESTS=OFF -DSPIRV_CROSS_CLI=OFF -DCMAKE_CXX_COMPILER=clang++ >/dev/null
  ninja -j2 -C $C spirv-cross-glsl spirv-cross-core | tail -2
  echo "spirv-cross: $(( $(date +%s) - t0 )) s"
fi
ls -la $C/*.a
echo "=== prep fim $(date '+%F %T')"
