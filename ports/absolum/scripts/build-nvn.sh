#!/bin/bash
# Build Vulkan for Absolum using the patched Animal Well Linux checkout.
export DM_GAMES_DIR=/mnt/d/Projetos/ports/absolum/profiles
cd ~/sw/droidplay-core || exit 1
grep -q DM_LINUX_DISPLAY dm/android/gfx_vk.c || exit 1
OUT=~/sw/abs-vk; mkdir -p $OUT/vpx $OUT/gen/0100A83022A22000 $OUT/obj $OUT/gen/asm $OUT/gen/shaders
DL=/mnt/d/Projetos/ports/animal-well/src/dmlinux
bash $DL/gen-compat.sh ~/sw/droidplay-core $OUT/compat
python3 dm/games/game.py header 0100A83022A22000 $OUT/gen/0100A83022A22000/game_profile.h > $OUT/game_py.log 2>&1 || { cat "$OUT/game_py.log"; exit 1; }
python3 dm/android/tools/build_stamp.py $OUT/gen/build_stamp.h > $OUT/stamp.log 2>&1 || printf '#define DM_BUILD_COMMIT "f9c4792"\n' > $OUT/gen/build_stamp.h
for s in dm/host/entry.S dm/gfx/nvn/nvn_entry.S dm/gfx/nvn/nvn_thunks.S; do python3 dm/android/tools/asm_elf.py $s $OUT/gen/asm/$(basename $s) || echo "asm_elf falhou $s"; done
# shaders internos do replay: glslangValidator no lugar do glslc do NDK (mesmo SPIR-V, saída como inicializador C)
for s in ds_copy.vert ds_copy_export.frag ds_copy_bits.frag bc_decode.comp gmem_test.comp gmem_test_noptr.comp gmem_probe.comp upscale_square.comp; do
  glslangValidator -V --target-env vulkan1.1 -x -o $OUT/gen/shaders/$s.hex dm/android/shaders/$s > $OUT/gen/shaders/$s.log 2>&1 || { echo "FALHA shader $s"; tail -3 $OUT/gen/shaders/$s.log; }
  { echo "{"; cat $OUT/gen/shaders/$s.hex; echo "}"; } > $OUT/gen/shaders/$s.inc
done
SR="$HOME/nsmbw/sysroot-trixie-arm64"
T="--target=aarch64-linux-gnu --sysroot=$SR -march=armv8-a -fsigned-char"
DEFS="-D_GNU_SOURCE -D__ANDROID__=1 -DDM_ANDROID=1 -DDM_GLIBC_EXIT=1 -DDM_GFX_VK=1 -DDM_LINUX_DISPLAY=1 -DDM_SPV_DUMP_ON=1 -DDM_AUDIO_ALSA=1 -DDM_LINUX_NARROW=1 -DDM_LINUX_VK10=1 -DDM_NORESERVE=MAP_NORESERVE"
CFLAGS="$T -std=gnu11 -O1 -ffixed-x18 -fPIC $DEFS -include dm_android.h -Wno-everything"
INC="-I$SR/usr/include/aarch64-linux-gnu -I$OUT/compat -Idm/host -Idm/gfx/nvn/include -Idm/gfx/nvn -Idm/gfx/tex -Idm/third_party/vulkan-headers/include -I$OUT/gen/0100A83022A22000 -I$OUT/gen -Idm/third_party/libvpx -Idm/third_party/stb_vorbis -Idm/android"
SRC=$(ls dm/host/*.c | grep -v -E 'hle_movie_avc.c|hle_movie_av1.c|hle_cheats.c'; ls dm/gfx/*.c dm/gfx/nvn/*.c dm/gfx/tex/*.c)
SRC="$SRC dm/android/plat_android.c dm/android/pac_android.c dm/android/ue_dynres_android.c dm/android/apple_stubs.c dm/android/vk_start.c dm/android/module_pack.c dm/android/gfx_vk.c dm/android/vk_driver.c dm/android/nvn_demo.c dm/android/build_stamp.c $DL/front_linux.c $DL/spv10.c $DL/linux_stubs.c $DL/coreaudio_alsa.c"
# The FNA3D title reaches the display with its vertical axis reversed on this frontend.
python3 - "$DL/front_linux.c" "$OUT/gen/front_linux.c" <<'PY'
from pathlib import Path
import sys
source, output = map(Path, sys.argv[1:])
text = source.read_text(encoding="utf-8")
anchor = "if (fr->flip) { bl.srcOffsets[0].y"
if text.count(anchor) != 2:
    raise SystemExit("Unexpected Vulkan frontend blit code")
output.write_text(text.replace(anchor, "if (!fr->flip) { bl.srcOffsets[0].y"), encoding="utf-8")
PY
if [ "${1:-}" = "--front-only" ]; then
  clang $CFLAGS $INC -c "$OUT/gen/front_linux.c" -o "$OUT/obj/$(echo "$DL/front_linux.c" | tr / _).o" || exit 1
else
bad=0
for f in $SRC; do
  o=$OUT/obj/$(echo $f | tr / _).o; opt=""; [ "$(basename $f)" = gfx_vk.c ] && opt="-O2"
  input=$f; [ "$f" != "$DL/front_linux.c" ] || input="$OUT/gen/front_linux.c"
  clang $CFLAGS $opt $INC -c "$input" -o $o 2> $o.err || { bad=$((bad+1)); echo "FALHA $f"; grep error: $o.err | head -6; }
done
for s in $OUT/gen/asm/*.S; do clang $T -fPIC -D__ANDROID__=1 $INC -c $s -o $OUT/obj/asm_$(basename $s).o 2> $OUT/obj/asm.err || { echo "FALHA asm $s"; head -5 $OUT/obj/asm.err; }; done
[ -d ~/sw/dmprobe2/vpx ] && cp -n ~/sw/dmprobe2/vpx/*.o $OUT/vpx/ 2>/dev/null
echo "falhas C: $bad"
[ $bad = 0 ] || exit 1
fi
clang $T --gcc-install-dir=/usr/lib/gcc-cross/aarch64-linux-gnu/14 -fuse-ld=lld -o $OUT/dmhost $OUT/obj/*.o $OUT/vpx/*.o -lm -ldl -lpthread -Wl,--error-limit=0 2> $OUT/link.err
rc=$?
echo "link rc=$rc"
grep -o "undefined symbol: [^ ]*" $OUT/link.err | awk '{print $3}' | sort -u > $OUT/undef.txt
echo "indefinidos: $(wc -l < $OUT/undef.txt)"; head -60 $OUT/undef.txt
grep -v -E 'undefined|referenced by|>>>' $OUT/link.err | head -5
[ "$rc" = 0 ] || exit "$rc"
sha256sum "$OUT/dmhost"

cp "$OUT/dmhost" /mnt/d/Projetos/ports/absolum/build/bin/absolum-nvn
