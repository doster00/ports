#!/bin/bash
# Contorno do compilador da libmali g29p1: SIGSEGV (addr 0x44) ao criar pipeline com shader que tem função auxiliar (OpFunctionCall com
# parâmetros ponteiro, o ajuste de escala do textureSize do tradutor). spirv-opt inline + remoção da função morta; bindings/interface iguais.
set -e
cd ~/sw/aw-spv
command -v spirv-opt >/dev/null || { echo "sem spirv-opt"; exit 1; }
n=0
for f in *.spv; do
  spirv-dis $f 2>/dev/null | grep -q OpFunctionCall || continue
  [ -f $f.orig ] || cp $f $f.orig
  spirv-opt --target-env=vulkan1.1 --merge-return --inline-entry-points-exhaustive --eliminate-dead-functions $f.orig -o $f
  spirv-val --target-env vulkan1.1 $f && echo "ok $f: $(spirv-dis $f.orig | wc -l) -> $(spirv-dis $f | wc -l) linhas, chamadas restantes $(spirv-dis $f | grep -c OpFunctionCall || true)"
  n=$((n+1))
done
echo "inlined: $n"
tar -C ~/sw -czf /mnt/d/Projetos/ports/animal-well/build/aw-spv.tgz aw-spv
