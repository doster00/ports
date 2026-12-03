#!/bin/bash
# Tamanho e leituras de textura dos shaders mais caros do perfil (SPIR-V traduzido, antes das reescritas do host).
cd ~/sw/aw-spv
for k in 87937c1e1581ad91 d301acea51fc3eb6 85ad86ea910354b5 0beb3e2482cee6fa 4ff61e31c7956800 8087d8ebdf9db3e5 287ac93d8df58825; do
  [ -f $k.spv ] || { echo "$k: sem arquivo"; continue; }
  d=$(spirv-dis $k.spv)
  o=$(spirv-opt -O $k.spv -o /tmp/$k.O.spv 2>/dev/null && spirv-dis /tmp/$k.O.spv | grep -c " = Op")
  printf "%s: %4d instr (%4s após spirv-opt -O), amostras %2d, loops %d, OpVariable Function %3d, conversões %3d, desvios %3d\n" $k \
    "$(echo "$d" | grep -c ' = Op')" "$o" "$(echo "$d" | grep -c OpImageSample)" "$(echo "$d" | grep -c OpLoopMerge)" \
    "$(echo "$d" | grep -c 'OpVariable .* Function')" "$(echo "$d" | grep -c -E 'OpConvert|OpBitcast')" "$(echo "$d" | grep -c OpBranchConditional)"
done
