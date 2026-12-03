#!/bin/bash
cd ~/sw/droidplay-core
echo "== descriptor indexing: onde e se é obrigatório"
grep -n -E 'descriptor_indexing|descriptorIndexing|runtimeDescriptorArray|UpdateAfterBind|PartiallyBound' dm/android/gfx_vk.c dm/android/gfx_vk_gmem_noptr.inc dm/android/*.h | head -20
echo "== gmem: cabeçalho do arquivo"
sed -n 1,40p dm/android/gfx_vk_gmem.inc | cut -c1-300
echo "== AHardwareBuffer usos"
grep -n 'AHardwareBuffer' dm/android/*.inc dm/android/*.c | head
echo "== modo null/noptr"
sed -n 1,25p dm/android/gfx_vk_gmem_noptr.inc | cut -c1-300
