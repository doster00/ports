#!/bin/bash
set -eu
mkdir -p /home/ark/rdr-validation
cd /home/ark/rdr-validation
apt download vulkan-validationlayers > download.log 2>&1 || { cat download.log; exit 1; }
for f in vulkan-validationlayers*.deb; do dpkg-deb -x "$f" root; done
find root -name '*json' -o -name '*so'
cat root/usr/share/vulkan/explicit_layer.d/VkLayer_khronos_validation.json | head -15
