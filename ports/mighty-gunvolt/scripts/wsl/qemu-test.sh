#!/bin/bash
# Roda o port no PC (qemu-aarch64 + Mesa llvmpipe + Xvfb), sem console. Uso: qemu-test.sh [segundos=60] [VAR=valor ...]
# Serve para paradas do runtime e imagem; NÃO mede desempenho nem memória do Mali. EW_TAG=nome separa rodadas.
P=/mnt/d/Projetos/ports/mightygunvolt-nx; W=$HOME/mgv; T=${EW_TAG:-a}; O=$W/runs/$T; R=${EW_ROOT:-$HOME/work/sysroot-trixie-arm64-psy}
SEC=${1:-60}; shift || true
rm -rf $O $W/run-data/nvn-*; mkdir -p $W/run-data $O/saves $O/shots
[ -n "${SAVE_FROM:-}" ] && cp -a $SAVE_FROM/. $O/saves/
rsync -a $P/build/guest/*.seg $P/build/run/romfs.section $W/run-data/; cp $P/build/bin/mgv-nx $O/
N=${EW_DISPLAY:-88}
Xvfb :$N -screen 0 ${EW_SCREEN:-1280x720}x24 +extension GLX >/dev/null 2>&1 & X=$!
sleep 1
export DISPLAY=:$N SDL_VIDEODRIVER=x11 SDL_VIDEO_X11_FORCE_EGL=1 SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=$O/audio.raw LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe
export AGG_DISPLAY_W=1280 AGG_DISPLAY_H=720 XX_RENDER_W=1280 XX_RENDER_H=720 XX_ASPECT=preserve
export T2_DISPLAY_BACKEND=sdl MEGAMAN_PROBE_SECONDS=0 T2_IMAGE_FILE_MAP=1 SDL_NO_SIGNAL_HANDLERS=1
export T2_SAVE_DIR=$O/saves T2_MEMORY_FLOOR_MIB=0 BC_DIAG=1 BC_GLES3=1 COTM_RUN_ID=$(date +%H%M%S | sed 's/^0*//')
export COTM_UNIFORM_PROGRAM_CACHE=1 COTM_TEXTURE_PARAMETER_CACHE=1 T2_READBACK_OFF=2 T2_LAZY_MESH=0 T2_TEXTURE_BUDGET_MIB=2048
export EW_AUDIO_TEST_DRIVER=1 T2_GPU_PIPELINE=0 BC_MEMORY_BUDGET_MIB=3200
export EW_SHADER_CACHE=$W/shader-cache EW_SHADER_MISS=$W/shader-miss BC_CAPTURE_FIRST=${BC_CAPTURE_FIRST:-5}
for v in "$@"; do export "$v"; done
cd $W/run-data
Q=$(command -v qemu-aarch64-darkos || command -v qemu-aarch64)
timeout -k 3 $SEC $Q ${QEMU_ARGS:-} -L $R -E LD_LIBRARY_PATH=$R/usr/lib/aarch64-linux-gnu:$R/usr/lib/aarch64-linux-gnu/pulseaudio $O/mgv-nx > $O/log.txt 2>&1 & G=$!
i=0; while kill -0 $G 2>/dev/null; do sleep ${EW_STEP:-5}; i=$((i+1)); import -display :$N -window root $O/shots/$(printf %03d $i).png 2>/dev/null; done
wait $G; echo "SAIDA=$?"; kill $X
mkdir -p $P/build/logs; cp $O/log.txt $P/build/logs/qemu-$T.txt; wc -l < $O/log.txt
tail -${EW_TAIL:-40} $O/log.txt | cut -c1-300
