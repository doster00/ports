#!/bin/bash
# Levanta o que o replay do DroidPlay usa de Vulkan 1.1 (núcleo) e a versão SPIR-V dos shaders internos.
cd ~/sw/droidplay-core/dm/android
for f in vkGetImageMemoryRequirements2 vkGetBufferMemoryRequirements2 vkBindImageMemory2 vkBindBufferMemory2 vkTrimCommandPool vkGetPhysicalDeviceFeatures2 \
  vkGetPhysicalDeviceProperties2 vkGetPhysicalDeviceFormatProperties2 vkGetPhysicalDeviceMemoryProperties2 vkCreateDescriptorUpdateTemplate \
  vkUpdateDescriptorSetWithTemplate vkGetDeviceQueue2 vkCmdDispatchBase vkGetPhysicalDeviceImageFormatProperties2 vkCreateSamplerYcbcrConversion \
  vkCmdDrawIndirectCount vkResetQueryPool vkCreateRenderPass2 vkCmdBeginRenderPass2 vkGetDescriptorSetLayoutSupport; do
  n=$(cat *.c *.inc *.h | grep -o "\b$f\b" | wc -l); [ "$n" -gt 0 ] && echo "$f $n"
done
echo "--- como as funções são carregadas"
grep -n "vkGetDeviceProcAddr\|VK_FUNCS\|#define VKF\|X(vk" vk_driver.c | head -20
echo "--- shaders internos (.inc): versão SPIR-V"
for f in shaders/*.inc *_comp.inc *_frag.inc *_vert.inc; do [ -f "$f" ] || continue; v=$(grep -o -m1 "0x0001[0-9a-f]*" "$f" | head -1); echo "$f $v"; done 2>/dev/null | sort -u | head -40
