#!/bin/bash
# f5-gdb.sh — roda o binário sob qemu -g e pega o backtrace no exit()
S=$HOME/work/sysroot-trixie-arm64-psy; W=$HOME/work/psychonauts-nx
B=${BIN:-$W/build/linux/v1/psychonauts.aarch64}
which gdb-multiarch gdb || exit 1
O=$W/build/runs/gdb; rm -rf $O; mkdir -p $O/userdata; cd $O
env PSYNX_PORT_DIR=$O PSYCHONAUTS_GAME_DIR=$W/game PSYCHONAUTS_USERDATA_ROOT=$O/userdata LD_LIBRARY_PATH=$S/usr/lib/aarch64-linux-gnu \
  PSYNX_SDL_VIDEODRIVER=x11 PSYNX_WINDOW_SIZE=640x480 PSYCHONAUTS_WINDOW_HIDDEN=1 PSYNX_NO_AFFINITY=1 PSYNX_REAL_CLOCK=0 PSYNX_SOUND_OUTPUT=0 "$@" \
  qemu-aarch64 -L $S -g 12345 $B &
sleep 2
cat > gdb.cmd <<G
set pagination off
set sysroot $S
file $B
target remote :12345
break exit
break _exit
continue
bt 4
p/x \$x30
x/16i \$x30-56
info registers x8 x9 x16 x17 x19 x20 x21
info registers x0
G
timeout 300 gdb-multiarch -q -batch -x gdb.cmd 2>&1 | grep -vE "^\[|warning" | tail -30
kill %1 2>/dev/null
