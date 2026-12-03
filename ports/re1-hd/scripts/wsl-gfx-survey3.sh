#!/bin/bash
# Leitura apenas: conversor SM3 (sm3msl).
R=~/re1-hd-work/RE1-Remake-Recomp/framework/win32
OUT=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-survey
cp $R/sm3msl.mk $OUT/sm3msl.mk.txt
wc -l $R/tools/sm3msl/* > $OUT/sm3msl-sizes.txt
head -80 $R/tools/sm3msl/sm3msl.cpp > $OUT/sm3msl-head.txt
grep -n -i "spirv_cross\|CompilerMSL\|CompilerGLSL\|dxbc_spv\|msl_options\|set_msl\|es *=\|version" $R/tools/sm3msl/sm3msl.cpp | head -60 > $OUT/sm3msl-grep.txt
grep -n -o "ps_[0-9]_[0-9x]\|vs_[0-9]_[0-9x]" -r ~/re1-hd-work/RE1-Remake-Recomp/build 2>/dev/null | head -3 >> $OUT/sm3msl-grep.txt
echo ok
