#!/bin/bash
# Compara capacidades/extensões/instruções de dois SPIR-V do Animal Well (o que funcionou e o que derrubou a libmali).
cd ~/sw/aw-spv
command -v spirv-dis >/dev/null || { echo "sem spirv-dis"; exit 1; }
for k in d301acea51fc3eb6 956f5e5ef09394f9; do
  spirv-dis $k.spv -o /tmp/$k.dis 2>&1 | head -2
  echo "== $k ($(wc -l < /tmp/$k.dis) linhas)"; grep -E "OpCapability|OpExtension|OpExecutionMode|OpDecorate .*(NonUniform|Coherent)" /tmp/$k.dis | sort | uniq -c
  grep -o -E "\bOp[A-Za-z0-9]+" /tmp/$k.dis | sort | uniq -c | sort -rn > /tmp/$k.ops
  python3 -c "import json;d=json.load(open('$k.res.json'));print({x:d[x] for x in d if x not in ('cbufs','cb_extents')})" 2>/dev/null | cut -c1-600
done
echo "== instruções só no 956f"; join -v2 -1 2 -2 2 <(sort -k2 /tmp/d301acea51fc3eb6.ops) <(sort -k2 /tmp/956f5e5ef09394f9.ops) | head -40
