#!/bin/bash
# Etapa (a): refaz em ES 3.2 só os shaders que falharam no glslang em 3.1
LOG=/mnt/d/Projetos/ports/re1-hd/experiments/gfx-a.log
exec > >(tee -a $LOG) 2>&1
echo "=== es 320 nas falhas de 310 $(date '+%F %T')"
G=~/re1-hd-work/gfx; O=$G/glsl320-fail; rm -rf $O; mkdir -p $O
for n in $(awk '$1!="0"{print $2}' $G/glsl310/val.txt); do
  b=${n%.*}; $G/sm3gles -v 320 $O $G/bin/$b.bin
  grep -n "shadow_lod\|textureLod\|textureGrad\|Shadow" $G/glsl310/$n | head -8
  glslangValidator $O/$n | head -5; echo "rc=$?"
done
