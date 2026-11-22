#!/bin/bash
ls /usr/share/vulkan/explicit_layer.d /usr/share/vulkan/implicit_layer.d /usr/share/vulkan/icd.d 2>/dev/null
command -v vulkaninfo || true
grep -E 'RD_DIAG frames|RD_DIAG graphics' /home/ark/rdr-diag-a4jK59/test.log | head -12
grep -E 'RD_DIAG frames|fps' /home/ark/rdr-diag-a4jK59/test.log | tail -12
find /usr/lib -name '*VkLayer*khronos*' -o -name '*VkLayer*validation*' 2>/dev/null
readelf --version-info /home/ark/rd-build/port/rdr/rdloader | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -3
