#!/bin/bash
set -eu
cd /mnt/d/Projetos/claude/gow-work
mkdir -p tools
cd tools
apt download binutils-arm-linux-gnueabihf
for p in binutils-arm-linux-gnueabihf*.deb; do dpkg-deb -x "$p" root; done
cd ..
nm -C gow-original > symbols.txt
readelf -l gow-original > segments.txt
strings -tx gow-original > strings.txt
grep -E 'gow_half_provider|gow_depth_format|profile.*select|select.*profile' symbols.txt | head -90
