#!/bin/bash
# Variante de teste: fragment shaders com RelaxedPrecision (FP16 na Mali, como o "precision mediump float" dos shaders GLES2 da NextOS). Saída ~/sw/aw-spvR.
set -e
I=~/sw/aw-spv; O=~/sw/aw-spvR; rm -rf $O; mkdir -p $O; cp $I/*.json $I/*.spv $O/
n=0
for j in $I/*.res.json; do
  k=$(basename $j .res.json); st=$(python3 -c "import json;print(json.load(open('$j')).get('stage',''))")
  [ "$st" = ps ] || continue
  spirv-opt --target-env=vulkan1.1 --relax-float-ops $I/$k.spv -o $O/$k.spv && spirv-val --target-env vulkan1.1 $O/$k.spv && n=$((n+1))
done
echo "fragment com RelaxedPrecision: $n; decorações no 87937c1e: $(spirv-dis $O/87937c1e1581ad91.spv | grep -c RelaxedPrecision)"
tar -C ~/sw -czf /mnt/d/Projetos/ports/animal-well/build/aw-spvR.tgz aw-spvR
