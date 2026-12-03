#!/bin/bash
# Variante de teste: todos os SPIR-V do Animal Well passados por spirv-opt -O (mem2reg, DCE...), validados. Saída ~/sw/aw-spvO (+ res.json iguais).
set -e
I=~/sw/aw-spv; O=~/sw/aw-spvO; rm -rf $O; mkdir -p $O
cp $I/*.json $O/
n=0; f=0
for s in $I/*.spv; do
  b=$(basename $s)
  if spirv-opt --target-env=vulkan1.1 -O $s -o $O/$b 2>/tmp/opt.err && spirv-val --target-env vulkan1.1 $O/$b 2>>/tmp/opt.err; then n=$((n+1)); else cp $s $O/$b; f=$((f+1)); echo "mantido original: $b ($(head -1 /tmp/opt.err))"; fi
done
echo "otimizados $n, mantidos $f"; du -sh $I $O
tar -C ~/sw -czf /mnt/d/Projetos/ports/animal-well/build/aw-spvO.tgz aw-spvO
