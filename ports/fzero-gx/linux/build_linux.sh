#!/bin/bash
# Build Linux do F-Zero GX. ARCH=x86_64 (padrão, roda no WSL) ou aarch64 (console).
set -e
ARCH=${ARCH:-x86_64}
S=~/fzerogx/src
L=/mnt/d/Projetos/ports/fzerogx/linux
D=$S/third_party/fzero-gx-decomp
if [ "$ARCH" = aarch64 ]; then PFX=aarch64-linux-gnu-; ARCHF="-march=armv8-a"; else PFX=; ARCHF=; fi
CC=${PFX}gcc
B=~/build/fzlinux-$ARCH
GAMEOBJ=$HOME/build/fzlinux-${PFX:-}gcc; GAMEOBJ=${GAMEOBJ%-}; [ "$ARCH" = x86_64 ] && GAMEOBJ=~/build/fzlinux-gcc || GAMEOBJ=~/build/fzlinux-aarch64-linux-gnu-gcc
cd $S
# 1) objetos do jogo (compile_game.py com gcc do Linux)
[ -f $GAMEOBJ/compile_game.json ] || FZ_CC=$(which $CC) python3 $L/compile_game_linux.py --decomp $D --out $GAMEOBJ
# 2) camada de plataforma (lista NX_SRC/NX_GAME_SRC do Makefile, trocando os arquivos de Switch)
PORT="src/launcher/log.c src/launcher/discscan.c src/launcher/config.c src/platform/card/gcmc.c src/platform/card/card_api.c
 src/compat/fzgx_platform.c src/compat/fzgx_debug.c src/platform/os/os_core.c src/platform/os/os_thread.c
 src/platform/os/os_module.c src/platform/os/os_mmu.c src/platform/dvd/dvd_fs.c src/platform/dvd/dvd.c
 src/platform/vi/vi.c src/platform/gx/gx_texture.c src/platform/gx/gx_gp.c src/platform/gx/gx_fifo.c
 src/platform/gx/gx_tev.c src/platform/gx/gx_xf.c src/platform/gx/gx_frame.c src/platform/gx/gx_spec_keys.c src/platform/gx/gx_spec_build.c src/platform/gx/gx_copy.c
 src/platform/gx/gx_addr.c src/platform/gx/gx_platform.c src/platform/pad/pad.c src/platform/pad/pad_script.c src/platform/ar/ar.c src/platform/ax/ax.c
 src/platform/ax/mix.c src/platform/ax/axfx.c src/platform/ax/ax_out.c src/platform/mtx/mtx.c
 src/launcher/game_run.c src/platform/os/os_sdk.c src/compat/mwcc_runtime.c src/compat/mwcc_frsqrte.c
 src/platform/gx/gx_api.c src/platform/gx/gx_misc.c src/platform/gx/gx_game.c
 $L/gx_gles.c $L/main_linux.c $L/stubs_linux.c"
INC="-I$L/nxshim -Isrc/launcher -Isrc/platform/card -Isrc/platform/os -Isrc/platform/dvd -Isrc/platform/vi -Isrc/platform/gx -Isrc/platform/pad -Isrc/platform/ar -Isrc/platform/ax -Isrc/compat"
CFL="-std=gnu11 -O2 -g -fsigned-char -fPIE $ARCHF -D_GNU_SOURCE -DFZ_LINUX $INC -I$D/include -I$GAMEOBJ/include $(pkg-config --cflags sdl2)"
mkdir -p $B/port; : > $B/port.err; OBJS=""
for f in $PORT; do o=$B/port/$(echo ${f#$L/} | tr / _ | sed 's/\.c$/.o/'); OBJS="$OBJS $o"
  if [ ! -f $o ] || [ $f -nt $o ] || [ -n "$FORCE" ] || [ "${f#$L/}" != "$f" ]; then
    extra=""; case $f in *os_sdk.c|*mwcc_*|*gx_api.c|*gx_misc.c|*gx_game.c|*os_core.c|*os_thread.c|*os_module.c|*os_mmu.c|*pad.c|*vi.c|*dvd*.c|*card_api.c|*ar.c|*ax.c|*mix.c|*axfx.c|*ax_out.c|*fzgx_platform.c) extra="-include src/compat/mwcc_intrinsics.h";; esac
    $CC $CFL $extra -c $f -o $o 2>>$B/port.err || echo "FALHOU $f" | tee -a $B/port.err
  fi
done
echo "camada: $(grep -c FALHOU $B/port.err) falhas"; grep -c "FALHOU" $B/port.err >/dev/null && exit 1 || true
# 3) quais fontes do jogo a camada (ou a libc) substitui
FZ_PREFIX=$PFX python3 $L/tools_linux.py link --decomp $D --objs $GAMEOBJ --port-objs $B/port --json $GAMEOBJ/link_game.json --md $B/link_summary.md > $B/link_game.out 2>&1 || { tail -20 $B/link_game.out; exit 1; }
# 4) arquivo do jogo (renomeia main e _prolog/_epilog dos módulos); o script do libnx é ignorado no Linux
printf 'SECTIONS\n{\n\t.data :\n\t{ }\n\t.bss :\n\t{ }\n}\n' > $B/dummy.ld
python3 $S/src/tools/game_archive.py --game $GAMEOBJ --prefix "$PFX" --out $B/libfzgx_game.a --linker-script $B/dummy.ld 2>&1 | tail -2
# 5) linker script e ligação
python3 $L/linkscript_linux.py ${PFX}ld libfzgx_game.a $B/libfzgx_game.objs $B/fzgame.ld
$CC -pie -o $B/fzerogx $OBJS $B/libfzgx_game.a -Wl,-T,$B/fzgame.ld -Wl,--gc-sections $(pkg-config --libs sdl2) -lGLESv2 -lm -lpthread 2> $B/link.err || true
echo "link: $(grep -c 'undefined reference' $B/link.err) undefined, $(grep -c 'multiple definition' $B/link.err) duplicados"; ls -la $B/fzerogx 2>/dev/null
# 6) shaders do projeto ao lado do executável (montados em tempo de execução para GLSL ES)
mkdir -p $B/shaders && cp $S/src/platform/gx/shaders/*.glsl $S/src/platform/gx/shaders/copy.vert $S/src/platform/gx/gx_*_core.inc $B/shaders/
