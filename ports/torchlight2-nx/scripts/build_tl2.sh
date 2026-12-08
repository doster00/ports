#!/usr/bin/env bash
# Compila o carregador torchlight2-nx (fonte GPL3 do NextOS/T2 + contrato gerado por prepare_tl2.py) para aarch64.
# Roda no WSL: zig cc (glibc 2.27 como piso), cabeçalhos SDL2/EGL/GLES do host copiados à parte,
# bibliotecas do aparelho substituídas por stubs só para o link (o binário usa as do firmware).
# Uso: build_tl2.sh  (a partir de qualquer pasta)
set -euo pipefail
port=$(cd "$(dirname "$0")/.." && pwd)
src=$port/src/20xx-base/PortCompat/research/switch-terminator2d-20261024/source
nat=$src/native fw=$src/framework
b=$port/build
stage=$b/stage obj=$b/obj link=$b/link sysinc=$b/sysinc
rm -rf "$stage" "$obj" "$b/bin/tl2-nx"; mkdir -p "$stage" "$obj" "$link" "$sysinc" "$b/bin"
cp "$nat"/*.h "$nat"/*.c "$nat"/*.S "$stage"/
cp -r "$nat/vendor" "$stage/"
cp "$b"/guest/*.h "$b"/guest/*.inc "$stage"/
# Catálogo de shaders (fase C): gerado no Windows por scripts/gen_shaders.sh; sem ele o stub do T2 seria usado calado.
[[ -f $b/guest/nvn_shader_sources.h ]] || { echo BUILD_FAILED_NO_SHADER_CATALOGUE; exit 1; }
[[ -d $port/src/tl2 ]] && cp "$port"/src/tl2/*.[hcS] "$stage"/ 2>/dev/null || true
# Ajustes do Torchlight sobre o fonte (só o que impede rodar); cada um é um script idempotente e verificado.
python3 "$port/scripts/patch_stage.py" "$stage" || { echo BUILD_FAILED_PATCH; exit 1; }
for d in SDL2 EGL GLES2 GLES3 KHR; do [[ -d $sysinc/$d ]] || cp -r /usr/include/$d "$sysinc/"; done
cp -n /usr/include/x86_64-linux-gnu/SDL2/_real_SDL_config.h "$sysinc/SDL2/" 2>/dev/null || true
cp -n /usr/include/zlib.h /usr/include/zconf.h "$sysinc/" 2>/dev/null || cp -n /usr/include/x86_64-linux-gnu/zconf.h "$sysinc/" || true
CC=(zig cc -target aarch64-linux-gnu.2.27 -mcpu=cortex_a35)
common=(-O2 -pthread -fno-strict-aliasing -D_GNU_SOURCE -DMESA_EGL_NO_X11_HEADERS -Wno-unused-function
        -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable -Wno-int-conversion
        -I"$sysinc" -I"$sysinc/SDL2")
nxin=(nxinput_gptk nxinput_gptk_live nxinput_gptk_loader nxinput_gptk_preinit nxinput_gptk4 nxinput_gptk4_bridge
      nxinput_gptk4_preinit nxinput_gptk_motion nxinput_sha256 nxinput_sdl_seam nxinput_sdl nxinput_portmaster
      nxinput_sovereign nxinput_authority nxinput_livedb nxinput_decision nxinput_provider nxinput_provider_linux
      nxinput_translate nxinput_godot nxinput_authority_v5)
pids=()
for s in "${nxin[@]}"; do
  "${CC[@]}" "${common[@]}" -std=c11 -D_POSIX_C_SOURCE=200809L -I"$fw/nxinput/include" -c "$fw/nxinput/src/$s.c" -o "$obj/$s.o" & pids+=($!)
done
"${CC[@]}" "${common[@]}" -std=c11 -D_POSIX_C_SOURCE=200809L -I"$fw/nxinput/include" -I"$fw/nxinput/engine-glue" \
  -c "$fw/nxinput/engine-glue/nxc6_glue.c" -o "$obj/nxc6_glue.o" & pids+=($!)
for s in nxaudio nxaudio_receipt nxaudio_runtime; do
  "${CC[@]}" "${common[@]}" -I"$fw/nxaudio/include" -c "$fw/nxaudio/src/$s.c" -o "$obj/$s.o" & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
inc=(-I"$stage" -I"$fw/nxaudio/include" -I"$fw/nxinput/include" -I"$fw/nxinput/engine-glue" -I"$fw/nxcompat/include"
     -I"$nat/shaders_stub")
defs=(-DMOMO_SHADERS=1 -DT2_SWITCH_INPUT=1 -DZERO_ZX_GAME=1 -DTL2_SDK8=1)
units=("$stage/loader.c" "$stage/entry.S" "$stage/nvn_bridge.S" "$stage/nxgl_frame_proof_adapter.c" "$stage/input_gptk.c"
       "$stage/t2_video.c" "$fw/nxcompat/src/nxcompat_settings.c" "$fw/nxcompat/src/nxcompat_sdl_optional.c"
       "$fw/nxcompat/src/nxcompat_video.c")
pids=()
for u in "${units[@]}"; do
  n=$(basename "$u"); n=${n%.*}_u.o
  "${CC[@]}" "${common[@]}" "${defs[@]}" "${inc[@]}" -c "$u" -o "$obj/$n" 2> "$obj/$n.err" & pids+=($!)
done
fail=0
for p in "${pids[@]}"; do wait "$p" || fail=1; done
for e in "$obj"/*.err; do [[ -s $e ]] && { echo "== $e"; grep -E "error|warning: implicit" "$e" | head -40; } || true; done
[[ $fail == 0 ]] || { echo BUILD_FAILED_COMPILE; exit 1; }
# Stubs de link a partir dos símbolos indefinidos (as bibliotecas reais são as do firmware).
undef=$(for o in "$obj"/*.o; do aarch64-linux-gnu-nm -u "$o"; done | awk '{print $2}' | sort -u)
mk() { # soname regex arquivo
  local so=$1 re=$2 out=$3 c=$link/${3%.so}.c
  echo "$undef" | grep -E "$re" | sed 's/.*/void &(void){}/' > "$c"
  "${CC[@]}" -shared -fPIC -Wl,-soname,"$so" "$c" -o "$link/$out"
}
mk libEGL.so.1 '^egl' libEGL.so
mk libGLESv2.so.2 '^gl[A-Z]' libGLESv2.so
mk libSDL2-2.0.so.0 '^SDL_' libSDL2.so
mk libz.so.1 '^(inflate|deflate|crc32|adler32|compress|uncompress|zlib|gz)' libz.so
"${CC[@]}" -O2 -pthread "$obj"/*.o -L"$link" -lEGL -lGLESv2 -lSDL2 -lz -lm -ldl -o "$b/bin/tl2-nx"
aarch64-linux-gnu-readelf -d "$b/bin/tl2-nx" | grep NEEDED
sha256sum "$b/bin/tl2-nx"
