#!/bin/bash
set -eu
mkdir -p /home/ark/rdr-software
cd /home/ark/rdr-software
apt download mesa-vulkan-drivers > download.log 2>&1 || { cat download.log; exit 1; }
for f in mesa-vulkan-drivers*.deb; do dpkg-deb -x "$f" root; done
find root/usr/share/vulkan/icd.d -iname '*lvp*' -print
ldd root/usr/lib/aarch64-linux-gnu/libvulkan_lvp.so
