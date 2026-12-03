#!/bin/bash
# vkpipe (com VKPIPE_API=10) + os 47 módulos convertidos para SPIR-V 1.0, com o estágio de cada um, para testar no Mali-G31 do R36S.
set -e
SR=/tmp/ts-sysroot/root; O=~/sw/vkpipe10; rm -rf $O; mkdir -p $O/spv
clang --target=aarch64-linux-gnu --sysroot=$SR --gcc-install-dir=/usr/lib/gcc-cross/aarch64-linux-gnu/14 -fuse-ld=lld -O1 \
  -I ~/sw/droidplay-core/dm/third_party/vulkan-headers/include -o $O/vkpipe /mnt/d/Projetos/ports/animal-well/src/dmlinux/tools/vkpipe.c -ldl
for f in ~/sw/aw-spv/*.spv; do
  b=$(basename $f); python3 /mnt/d/Projetos/ports/animal-well/src/dmlinux/tools/spv10.py $f $O/spv/$b
  st=$(spirv-dis $O/spv/$b | grep -m1 -o "OpEntryPoint [A-Za-z]*" | cut -d' ' -f2); echo "$st $b" >> $O/stages.txt
done
sort $O/stages.txt | cut -d' ' -f1 | uniq -c
tar -C ~/sw -czf /mnt/d/Projetos/ports/animal-well/build/vkpipe10.tgz vkpipe10
