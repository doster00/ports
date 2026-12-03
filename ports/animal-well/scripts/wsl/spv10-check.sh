#!/bin/bash
# Converte os módulos despejados em execução (~/sw/spvdump) para SPIR-V 1.0 e valida para Vulkan 1.0 (alvo: Mali-G31 do R36S).
IN=${1:-~/sw/spvdump}; O=${2:-/tmp/spv10}; mkdir -p $O; ok=0; bad=0
echo "$(ls $IN/*.spv | wc -l) módulos em $IN"
for f in $IN/*.spv; do
  b=$(basename $f)
  python3 /mnt/d/Projetos/ports/animal-well/src/dmlinux/tools/spv10.py $f $O/$b || { echo "conversão falhou: $b"; bad=$((bad+1)); continue; }
  if spirv-val --target-env vulkan1.0 $O/$b 2>$O/$b.err; then ok=$((ok+1)); else bad=$((bad+1)); echo "== $b"; head -3 $O/$b.err; fi
done
echo "ok=$ok bad=$bad"
