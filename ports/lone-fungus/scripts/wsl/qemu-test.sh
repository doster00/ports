#!/bin/bash
# Roda o port no PC (qemu-aarch64 + Mesa llvmpipe + Xvfb), sem console. Uso: qemu-test.sh [segundos=50] [VAR=valor ...]
# Serve para paradas do runtime e imagem; NÃO serve para medir desempenho nem memória do Mali.
P=/mnt/d/Projetos/ports/lonefungus; W=$HOME/lf; T=${LF_TAG:-a}; O=$W/run-$T; R=${LF_ROOT:-$HOME/work/sysroot-trixie-arm64-psy}
SEC=${1:-50}; shift || true
rm -rf $O; mkdir -p $W/data $O/saves $O/shots
rsync -a $P/build/guest/*.seg $W/data/; rsync -a --size-only $P/gamedata/switch/romfs.section $W/data/
cp $P/build/bin/lonefungus-nx $O/
[ -n "$LF_SAVES" ] && cp $LF_SAVES/{counter1,pins01,save01,settings.ini} $O/saves/
N=${LF_DISPLAY:-87}
Xvfb :$N -screen 0 ${LF_SCREEN:-640x360}x24 +extension GLX >/dev/null 2>&1 & X=$!
sleep 1
export DISPLAY=:$N SDL_VIDEODRIVER=x11 SDL_VIDEO_X11_FORCE_EGL=1 LF_AUDIO_DISK=1 SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=$O/audio.raw LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe
export AGG_DISPLAY_W=1280 AGG_DISPLAY_H=720 XX_RENDER_W=1280 XX_RENDER_H=720 XX_ASPECT=preserve
export T2_DISPLAY_BACKEND=sdl MEGAMAN_PROBE_SECONDS=0 T2_IMAGE_FILE_MAP=1 SDL_NO_SIGNAL_HANDLERS=1
export T2_SAVE_DIR=$O/saves T2_MEMORY_FLOOR_MIB=48 AW_RELEASE=1
for v in "$@"; do export "$v"; done
cd $W/data
Q=$(command -v qemu-aarch64-darkos || command -v qemu-aarch64)
timeout -k 3 $SEC $Q ${QEMU_DFILTER:+-dfilter $QEMU_DFILTER} -L $R -E LD_LIBRARY_PATH=$R/usr/lib/aarch64-linux-gnu:$R/usr/lib/aarch64-linux-gnu/pulseaudio $O/lonefungus-nx > $O/log.txt 2>&1 & G=$!
i=0; while kill -0 $G 2>/dev/null; do sleep ${LF_STEP:-6}; i=$((i+1)); PID=$(pgrep -f "^[^ ]*qemu[^ ]* .*$O/lonefungus-nx" | tail -1); cat /proc/$PID/smaps > $O/smaps.new 2>/dev/null && [ -s $O/smaps.new ] && mv $O/smaps.new $O/smaps.txt; (echo "t=$i"; for x in /proc/$PID/task/*; do echo "$(cat $x/comm) $(cut -d")" -f2- $x/stat | awk "{print \$12+\$13}")"; done | sort -k2 -rn | head -6) >> $O/threads.txt 2>/dev/null; import -display :$N -window root $O/shots/$(printf %02d $i).png 2>/dev/null || xwd -display :$N -root -silent > $O/shots/$(printf %02d $i).xwd 2>/dev/null; done
wait $G; echo "SAIDA=$?"
kill $X
cp $O/log.txt $P/build/qemu-log-$T.txt; wc -l $O/log.txt; grep -vE "XX_GPA_FALLBACK|XX_FPS|CC_ROMFS_MMAP|ROMFS_READ" $O/log.txt | tail -${LF_TAIL:-25} | cut -c1-260; grep XX_FPS $O/log.txt | tail -2
