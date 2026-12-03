#!/bin/bash
cd ~/sw/droidplay-core/dm/android
grep -n -E "void rp_end\(" gfx_vk*.inc gfx_vk.c
n=$(grep -n -E "^static (inline )?void rp_end\(" gfx_vk_draw.inc gfx_vk.c | head -1)
f=${n%%:*}; l=$(echo "$n" | cut -d: -f2)
sed -n "${l},$((l+22))p" $f | cut -c1-230
