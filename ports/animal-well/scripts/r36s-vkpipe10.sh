#!/bin/bash
# R36S: cria um pipeline por fragment shader (SPIR-V 1.0) com o vertex principal, numa instância Vulkan 1.0. Sem janela.
cd ~/vkpipe10 || exit 1; VS=spv/0b0ac46ce1bb16d0.spv; ok=0; bad=0
grep -q "Vertex 0b0ac46ce1bb16d0.z.spv" stages.txt && { VKPIPE_API=10 ./vkpipe spv/0b0ac46ce1bb16d0.z.spv spv/$(awk '/Fragment/{print $2; exit}' stages.txt) >/dev/null 2>&1 && echo "vs .z ok" || echo "vs .z FALHOU"; }
for fs in $(awk '/Fragment/{print $2}' stages.txt); do
  t0=$(date +%s%N); out=$(VKPIPE_API=10 timeout 60 ./vkpipe $VS spv/$fs 2>&1); rc=$?; ms=$(( ($(date +%s%N)-t0)/1000000 ))
  if [ $rc = 0 ]; then ok=$((ok+1)); else bad=$((bad+1)); echo "FALHOU rc=$rc $fs ($ms ms): $(echo "$out" | tail -2 | tr '\n' ' ')"; fi
  [ $ms -gt 3000 ] && echo "lento: $fs $ms ms"
done
echo "pipelines ok=$ok falhas=$bad"
