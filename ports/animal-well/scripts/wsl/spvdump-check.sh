#!/bin/bash
cd ~/sw; rm -rf spvdump; tar xzf /mnt/d/Projetos/ports/animal-well/build/spvdump.tgz; cd spvdump
for f in *.spv; do printf "%-32s " $f; spirv-val --target-env vulkan1.1 $f 2>&1 | head -2 | tr '\n' ' '; echo; done
for f in 004_d301acea51fc3eb6.spv 006_956f5e5ef09394f9.spv; do spirv-dis $f -o /tmp/$f.dis; done
echo "== diff da cabeça (capabilities, decorações, tipos de imagem)"
diff <(grep -E "OpCapability|OpExtension|OpDecorate|OpTypeImage|OpTypeSampledImage|OpVariable .*UniformConstant" /tmp/004_d301acea51fc3eb6.spv.dis | sed 's/%[0-9]*//g' | sort -u) <(grep -E "OpCapability|OpExtension|OpDecorate|OpTypeImage|OpTypeSampledImage|OpVariable .*UniformConstant" /tmp/006_956f5e5ef09394f9.spv.dis | sed 's/%[0-9]*//g' | sort -u)
echo "== uso da imagem no 956f final"; grep -n -E "OpImage|OpSampledImage|OpLoad .*(image|tex|sampler)" /tmp/006_956f5e5ef09394f9.spv.dis | head -20
grep -n -E "OpTypeImage|OpTypeSampledImage" /tmp/006_956f5e5ef09394f9.spv.dis
