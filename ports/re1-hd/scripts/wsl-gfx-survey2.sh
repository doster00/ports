#!/bin/bash
# Leitura apenas: API do backend Metal (mtlr_*) e conversao de shaders SM3.
R=~/re1-hd-work/RE1-Remake-Recomp
OUT=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-survey
cd $R
cat framework/win32/runtime/runtime-files 2>/dev/null
for f in framework/win32/runtime/mtl_render.h; do cp $f $OUT/mtl_render.h.txt; done
wc -l framework/win32/runtime/mtl_render.m src/render/* framework/win32/runtime/d3d9_bridge.cpp > $OUT/sizes.txt
grep -rln "sm3msl\|sm3_" --include=*.py --include=*.c --include=*.h --include=*.cpp --include=*.mk --include=Makefile . 2>/dev/null | grep -v third_party > $OUT/sm3-files.txt
ls framework/win32/runtime framework/win32/tools tools >> $OUT/sm3-files.txt
grep -n "sm3\|shader\|SHADER" Makefile | head -40 > $OUT/makefile-shaders.txt
echo ok
