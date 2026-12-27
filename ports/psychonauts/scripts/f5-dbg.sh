#!/bin/bash
W=$HOME/work/psychonauts-nx; S=$HOME/work/sysroot-trixie-arm64-psy
O=$W/build/runs/dbg; rm -rf $O; mkdir -p $O; cd $O
env PSYNX_PORT_DIR=$O PSYCHONAUTS_GAME_DIR=$W/game QEMU_LD_PREFIX=$S LD_LIBRARY_PATH=$S/usr/lib/aarch64-linux-gnu:$S/lib/aarch64-linux-gnu \
  timeout 10 qemu-aarch64 $W/build/linux/v1/psychonauts.aarch64; echo rc=$?
ls $O $O/logs; head -20 $O/logs/early.txt $O/logs/psychonauts.log
echo ---; timeout 5 qemu-aarch64 -L $S $W/build/linux/v1/psychonauts.aarch64 --help; echo rc=$?
echo ---; env QEMU_LD_PREFIX=$S LD_LIBRARY_PATH=$S/usr/lib/aarch64-linux-gnu:$S/lib/aarch64-linux-gnu qemu-aarch64 $S/lib/ld-linux-aarch64.so.1 --list $W/build/linux/v1/psychonauts.aarch64 | grep -i "not found"
