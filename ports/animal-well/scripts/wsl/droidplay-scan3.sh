#!/bin/bash
cd ~/sw/droidplay-core
git sparse-checkout add /dm/tools/nso_asm.py /dm/tools/patch_nso.py /dm/games/game.py >/dev/null 2>&1
echo "== LSE emitido pelo reescritor?"
grep -n -i -E "'(cas|casal|ldadd|swp|ldset)" dm/tools/nso_asm.py dm/tools/patch_nso.py | head
echo "== recursos Vulkan pedidos no gfx_vk"
grep -o -E 'VK_(KHR|EXT)_[a-z0-9_]+' dm/android/gfx_vk.c dm/android/vk_start.c dm/android/*.inc | sort | uniq -c | sort -rn | head -40
grep -n -E 'descriptorIndexing|runtimeDescriptorArray|bufferDeviceAddress|shaderInt64|textureCompressionBC|robustBufferAccess|nullDescriptor|independentBlend|geometryShader|fragmentStoresAndAtomics|vertexPipelineStoresAndAtomics|shaderStorageImageWriteWithoutFormat|maxPerStageDescriptor' dm/android/vk_start.c dm/android/gfx_vk.c | head -40
echo "== perfil Animal Well"
ls -la dm/games/010020D01AD24000
cat dm/games/010020D01AD24000/game.tsv 2>/dev/null
cat dm/games/010020D01AD24000/android_defaults.txt 2>/dev/null
