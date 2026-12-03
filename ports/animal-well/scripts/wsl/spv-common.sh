#!/bin/bash
# O que os shaders que derrubam a libmali têm em comum e o que funcionou não tem (instruções e decorações).
cd ~/sw/aw-spv
ok=d301acea51fc3eb6; bad="956f5e5ef09394f9 b09670068ca42e47"
for k in $ok $bad; do spirv-dis $k.spv -o /tmp/$k.dis; grep -o -E "\bOp[A-Za-z0-9]+|Decorate %[0-9a-z_]+ [A-Za-z]+|Capability [A-Za-z0-9]+" /tmp/$k.dis | sed 's/%[0-9a-z_]* //' | sort -u > /tmp/$k.set; done
comm -12 /tmp/956f5e5ef09394f9.set /tmp/b09670068ca42e47.set | comm -23 - /tmp/$ok.set
echo "== função auxiliar no 956f:"; awk '/OpFunction /{f++} f>=2' /tmp/956f5e5ef09394f9.dis | head -40
echo "== quantos dos 45 pixel shaders têm OpImageQuerySizeLod / OpFunctionCall:"
n1=0; n2=0; for f in *.spv; do spirv-dis $f 2>/dev/null | grep -q OpImageQuerySizeLod && n1=$((n1+1)); spirv-dis $f 2>/dev/null | grep -q OpFunctionCall && n2=$((n2+1)); done; echo "querysize=$n1 functioncall=$n2"
