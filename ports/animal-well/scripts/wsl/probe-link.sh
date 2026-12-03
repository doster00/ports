#!/bin/bash
# Sondagem 2: compila com __ANDROID__ (caminho x18), assembly convertido, libvpx, e liga o dmhost (gfx null) para aarch64 glibc.
cd ~/sw/droidplay-core
OUT=~/sw/dmprobe2; mkdir -p $OUT/vpx; [ -d ~/sw/vpx-cache ] || { mkdir -p ~/sw/vpx-cache; }; rm -rf $OUT/obj $OUT/gen; mkdir -p $OUT/gen/010020D01AD24000 $OUT/obj $OUT/vpx $OUT/gen/asm
DL=/mnt/d/Projetos/ports/animal-well/src/dmlinux
bash $DL/gen-compat.sh ~/sw/droidplay-core $OUT/compat
python3 $DL/apply-patches.py ~/sw/droidplay-core || exit 1
python3 dm/games/game.py header 010020D01AD24000 $OUT/gen/010020D01AD24000/game_profile.h > $OUT/game_py.log 2>&1 || echo "game.py falhou"
python3 dm/android/tools/build_stamp.py $OUT/gen/build_stamp.h > $OUT/stamp.log 2>&1 || printf '#define DM_BUILD_COMMIT "f9c4792"\n' > $OUT/gen/build_stamp.h
for s in dm/host/entry.S dm/gfx/nvn/nvn_entry.S dm/gfx/nvn/nvn_thunks.S; do
  python3 dm/android/tools/asm_elf.py $s $OUT/gen/asm/$(basename $s) || echo "asm_elf falhou $s"
done
SR=/tmp/ts-sysroot/root
T="--target=aarch64-linux-gnu --sysroot=$SR -march=armv8-a -fsigned-char"
CFLAGS="$T -std=gnu11 -O1 -ffixed-x18 -fPIC -D_GNU_SOURCE -D__ANDROID__=1 -DDM_ANDROID=1 -DDM_GLIBC_EXIT=1 -include dm_android.h -Wno-everything"
INC="-I$OUT/compat -Idm/host -Idm/gfx/nvn/include -Idm/gfx/nvn -Idm/gfx/tex -Idm/third_party/vulkan-headers/include -I$OUT/gen/010020D01AD24000 -I$OUT/gen -Idm/third_party/libvpx -Idm/third_party/stb_vorbis -Idm/android"
SRC=$(ls dm/host/*.c | grep -v -E 'hle_movie_avc.c|hle_movie_av1.c|hle_cheats.c'; ls dm/gfx/*.c dm/gfx/nvn/*.c dm/gfx/tex/*.c)
SRC="$SRC dm/android/plat_android.c dm/android/pac_android.c dm/android/ue_dynres_android.c dm/android/apple_stubs.c dm/android/vk_start.c dm/android/module_pack.c dm/android/gfx_null.c dm/android/front_cli.c dm/android/nvn_demo.c dm/android/build_stamp.c"
bad=0
for f in $SRC; do
  o=$OUT/obj/$(echo $f | tr / _).o
  clang $CFLAGS $INC -c $f -o $o 2> $o.err || { bad=$((bad+1)); echo "FALHA $f"; grep error: $o.err | head -3; }
done
for s in $OUT/gen/asm/*.S; do
  clang $T -fPIC -D__ANDROID__=1 $INC -c $s -o $OUT/obj/asm_$(basename $s).o 2> $OUT/obj/asm_$(basename $s).err || { echo "FALHA asm $s"; head -5 $OUT/obj/asm_$(basename $s).err; }
done
nv=0
for f in $(find dm/third_party/libvpx -name '*.c'); do
  o=$OUT/vpx/$(echo $f | tr / _).o; [ -s $o ] && continue
  clang $T -O2 -w -fPIC -Idm/third_party/libvpx -Idm/third_party/libvpx/config -c $f -o $o 2> $OUT/vpx/$(basename $f).err || nv=$((nv+1))
done
echo "compilados; falhas C: $bad; falhas libvpx: $nv"
clang $T -fuse-ld=lld -o $OUT/dmhost $OUT/obj/*.o $OUT/vpx/*.o -lm -ldl -lpthread -Wl,--error-limit=0 2> $OUT/link.err
echo "link rc=$?"
grep -o "undefined symbol: [^ ]*" $OUT/link.err | awk '{print $3}' | sort -u > $OUT/undef.txt
echo "símbolos indefinidos: $(wc -l < $OUT/undef.txt)"; head -100 $OUT/undef.txt
grep -v undefined $OUT/link.err | grep -i error | head -5
