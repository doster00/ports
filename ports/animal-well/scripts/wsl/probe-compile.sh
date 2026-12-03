#!/bin/bash
# Sondagem: compila (sem ligar) as fontes do dmhost do DroidPlay para aarch64 glibc (sysroot trixie).
cd ~/sw/droidplay-core
OUT=~/sw/dmprobe; rm -rf $OUT; mkdir -p $OUT/gen/010020D01AD24000 $OUT/obj
python3 dm/games/game.py header 010020D01AD24000 $OUT/gen/010020D01AD24000/game_profile.h || echo "game.py falhou"
echo '#define DM_BUILD_COMMIT "f9c4792" 
#define DM_BUILD_VERSION "probe"' > $OUT/gen/build_stamp.h
SR=/tmp/ts-sysroot/root
DL=/mnt/d/Projetos/ports/animal-well/src/dmlinux
bash $DL/gen-compat.sh ~/sw/droidplay-core $OUT/compat
CFLAGS="--target=aarch64-linux-gnu --sysroot=$SR -std=gnu11 -O1 -fsigned-char -ffixed-x18 -fPIC -march=armv8-a -D_GNU_SOURCE -DDM_ANDROID=1 -include dm_android.h -Wno-everything"
INC="-I$OUT/compat -Idm/host -Idm/gfx/nvn/include -Idm/gfx/nvn -Idm/gfx/tex -Idm/third_party/vulkan-headers/include -I$OUT/gen/010020D01AD24000 -I$OUT/gen -Idm/third_party/libvpx -Idm/third_party/stb_vorbis -Idm/android"
SRC=$(ls dm/host/*.c | grep -v -E 'hle_movie_avc.c|hle_movie_av1.c|hle_cheats.c'; ls dm/gfx/*.c dm/gfx/nvn/*.c dm/gfx/tex/*.c 2>/dev/null)
SRC="$SRC dm/android/plat_android.c dm/android/pac_android.c dm/android/ue_dynres_android.c dm/android/apple_stubs.c dm/android/vk_start.c dm/android/module_pack.c dm/android/gfx_null.c dm/android/front_cli.c dm/android/nvn_demo.c"
ok=0; bad=0
for f in $SRC; do
  o=$OUT/obj/$(echo $f | tr / _).o
  if clang $CFLAGS $INC -c $f -o $o 2> $OUT/obj/$(basename $f).err; then ok=$((ok+1)); else bad=$((bad+1)); echo "FALHA $f: $(grep -c 'error:' $OUT/obj/$(basename $f).err) erros"; fi
done
echo "ok=$ok falhas=$bad"
cat $OUT/obj/*.err | grep 'error:' | sed -E 's/^[^ ]+ error: //' | sort | uniq -c | sort -rn | head -60
