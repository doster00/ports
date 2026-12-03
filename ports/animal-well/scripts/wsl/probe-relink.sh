#!/bin/bash
# Liga de novo o dmhost da sondagem 2 (objetos em ~/sw/dmprobe2), com o runtime do gcc 14 (igual ao trixie).
OUT=~/sw/dmprobe2; SR=/tmp/ts-sysroot/root
T="--target=aarch64-linux-gnu --sysroot=$SR -march=armv8-a --gcc-install-dir=/usr/lib/gcc-cross/aarch64-linux-gnu/14"
DL=/mnt/d/Projetos/ports/animal-well/src/dmlinux
cd ~/sw/droidplay-core
INC="-I$OUT/compat -Idm/host -Idm/gfx/nvn/include -Idm/gfx/nvn -Idm/gfx/tex -Idm/third_party/vulkan-headers/include -I$OUT/gen/010020D01AD24000 -I$OUT/gen -Idm/android"
clang $T -std=gnu11 -O1 -ffixed-x18 -fPIC -D_GNU_SOURCE -D__ANDROID__=1 -DDM_ANDROID=1 -include dm_android.h -Wno-everything $INC -c $DL/linux_stubs.c -o $OUT/obj/dmlinux_stubs.o || exit 1
clang $T -fuse-ld=lld -o $OUT/dmhost $OUT/obj/*.o $OUT/vpx/*.o -lm -ldl -lpthread -Wl,--error-limit=0 2> $OUT/link.err
echo "link rc=$?"
grep -o "undefined symbol: [^ ]*" $OUT/link.err | awk '{print $3}' | sort -u > $OUT/undef.txt
echo "símbolos indefinidos: $(wc -l < $OUT/undef.txt)"; head -150 $OUT/undef.txt
grep -v -E 'undefined|referenced by|>>>' $OUT/link.err | head -10
ls -la $OUT/dmhost 2>/dev/null && file $OUT/dmhost
