#!/bin/bash
# Etapa (a): leitura do conversor e do ambiente (nada compilado)
R=~/re1-hd-work/RE1-Remake-Recomp
O=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-a; mkdir -p $O
cp $R/framework/win32/tools/sm3msl/sm3msl.cpp $O/sm3msl.cpp.txt
ls -la $R/framework/win32/tools/sm3msl/ > $O/ls-sm3msl.txt
cat $R/framework/win32/tools/sm3msl/*.h > $O/sm3msl-h.txt 2>/dev/null
find $R -name sm3msl.h -o -name 'sm3_shaders.inc' -o -name arc_shaders.py | grep -v /build/ > $O/find.txt
for f in $(cat $O/find.txt); do cp $f $O/$(basename $f).txt; done
cp $R/framework/win32/sm3msl.mk $O/sm3msl.mk.txt
{ find ~/re1-hd-work -name 'libdxbc_spv*.a' -o -name 'libspirv-cross-*.a' 2>/dev/null
  which glslangValidator glslang innoextract clang clang++ g++ cmake ninja python3
  nproc; free -m; } > $O/env.txt 2>&1
grep -rn "sm3_shaders.inc\|sm3msl" $R --include=*.mk --include=Makefile --include=*.py --include=*.sh -l 2>/dev/null | grep -v /build > $O/refs.txt
echo ok
