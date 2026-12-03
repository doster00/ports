#!/bin/bash
# dmhost Linux com imagem: gfx_vk.c (replay NVN em Vulkan) + front_linux.c (VK_KHR_display, evdev) + vk_driver.c. Saída ~/sw/dmvk/dmhost.
cd ~/sw/droidplay-core
git sparse-checkout add /dm/third_party/libadrenotools/include/ /dm/android/shaders/ >/dev/null 2>&1
OUT=~/sw/dmvk; mkdir -p $OUT/vpx; rm -rf $OUT/obj $OUT/gen; mkdir -p $OUT/gen/010020D01AD24000 $OUT/obj $OUT/gen/asm $OUT/gen/shaders
DL=/mnt/d/Projetos/ports/animal-well/src/dmlinux
bash $DL/gen-compat.sh ~/sw/droidplay-core $OUT/compat
# patches sempre sobre o original: restaura do git os arquivos que o apply-patches.py toca (evita aplicar duas vezes uma versão nova do patch)
( cd ~/sw/droidplay-core && git checkout -- dm/host/hle_thread.c dm/host/hle_svc.c dm/android/gfx_vk.c dm/android/gfx_vk_lmod.inc dm/android/gfx_vk_draw.inc )
python3 $DL/apply-patches.py ~/sw/droidplay-core || exit 1
python3 dm/games/game.py header 010020D01AD24000 $OUT/gen/010020D01AD24000/game_profile.h > $OUT/game_py.log 2>&1 || echo "game.py falhou"
python3 dm/android/tools/build_stamp.py $OUT/gen/build_stamp.h > $OUT/stamp.log 2>&1 || printf '#define DM_BUILD_COMMIT "f9c4792"\n' > $OUT/gen/build_stamp.h
for s in dm/host/entry.S dm/gfx/nvn/nvn_entry.S dm/gfx/nvn/nvn_thunks.S; do python3 dm/android/tools/asm_elf.py $s $OUT/gen/asm/$(basename $s) || echo "asm_elf falhou $s"; done
# shaders internos do replay: glslangValidator no lugar do glslc do NDK (mesmo SPIR-V, saída como inicializador C)
for s in ds_copy.vert ds_copy_export.frag ds_copy_bits.frag bc_decode.comp gmem_test.comp gmem_test_noptr.comp gmem_probe.comp upscale_square.comp; do
  glslangValidator -V --target-env vulkan1.1 -x -o $OUT/gen/shaders/$s.hex dm/android/shaders/$s > $OUT/gen/shaders/$s.log 2>&1 || { echo "FALHA shader $s"; tail -3 $OUT/gen/shaders/$s.log; }
  { echo "{"; cat $OUT/gen/shaders/$s.hex; echo "}"; } > $OUT/gen/shaders/$s.inc
done
SR=/tmp/ts-sysroot/root
T="--target=aarch64-linux-gnu --sysroot=$SR -march=armv8-a -fsigned-char"
DEFS="-D_GNU_SOURCE -D__ANDROID__=1 -DDM_ANDROID=1 -DDM_GLIBC_EXIT=1 -DDM_GFX_VK=1 -DDM_LINUX_DISPLAY=1 -DDM_SPV_DUMP_ON=1 -DDM_AUDIO_ALSA=1 -DDM_LINUX_NARROW=1 -DDM_LINUX_VK10=1 -DDM_NORESERVE=MAP_NORESERVE"
CFLAGS="$T -std=gnu11 -O1 -ffixed-x18 -fPIC $DEFS -include dm_android.h -Wno-everything"
INC="-I$OUT/compat -Idm/host -Idm/gfx/nvn/include -Idm/gfx/nvn -Idm/gfx/tex -Idm/third_party/vulkan-headers/include -I$OUT/gen/010020D01AD24000 -I$OUT/gen -Idm/third_party/libvpx -Idm/third_party/stb_vorbis -Idm/android"
SRC=$(ls dm/host/*.c | grep -v -E 'hle_movie_avc.c|hle_movie_av1.c|hle_cheats.c'; ls dm/gfx/*.c dm/gfx/nvn/*.c dm/gfx/tex/*.c)
SRC="$SRC dm/android/plat_android.c dm/android/pac_android.c dm/android/ue_dynres_android.c dm/android/apple_stubs.c dm/android/vk_start.c dm/android/module_pack.c dm/android/gfx_vk.c dm/android/vk_driver.c dm/android/nvn_demo.c dm/android/build_stamp.c $DL/front_linux.c $DL/spv10.c $DL/linux_stubs.c $DL/coreaudio_alsa.c"
bad=0
for f in $SRC; do
  o=$OUT/obj/$(echo $f | tr / _).o; opt=""; [ "$(basename $f)" = gfx_vk.c ] && opt="-O2"
  clang $CFLAGS $opt $INC -c $f -o $o 2> $o.err || { bad=$((bad+1)); echo "FALHA $f"; grep error: $o.err | head -6; }
done
for s in $OUT/gen/asm/*.S; do clang $T -fPIC -D__ANDROID__=1 $INC -c $s -o $OUT/obj/asm_$(basename $s).o 2> $OUT/obj/asm.err || { echo "FALHA asm $s"; head -5 $OUT/obj/asm.err; }; done
[ -d ~/sw/dmprobe2/vpx ] && cp -n ~/sw/dmprobe2/vpx/*.o $OUT/vpx/ 2>/dev/null
echo "falhas C: $bad"
[ $bad = 0 ] || exit 1
clang $T --gcc-install-dir=/usr/lib/gcc-cross/aarch64-linux-gnu/14 -fuse-ld=lld -o $OUT/dmhost $OUT/obj/*.o $OUT/vpx/*.o -lm -ldl -lpthread -Wl,--error-limit=0 2> $OUT/link.err
echo "link rc=$?"
grep -o "undefined symbol: [^ ]*" $OUT/link.err | awk '{print $3}' | sort -u > $OUT/undef.txt
echo "indefinidos: $(wc -l < $OUT/undef.txt)"; head -60 $OUT/undef.txt
grep -v -E 'undefined|referenced by|>>>' $OUT/link.err | head -5
[ -f $OUT/dmhost ] && sha256sum $OUT/dmhost
