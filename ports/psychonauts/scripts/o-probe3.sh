#!/bin/bash
cd ~/work/psychonauts-nx
B=build/linux/v11/psychonauts.aarch64
aarch64-linux-gnu-nm -S --size-sort $B | grep -i ' t sub_' | tail -3
F=$(aarch64-linux-gnu-nm $B | grep -i ' t sub_' | awk 'NR==5000{print $3}')
echo "== $F"
aarch64-linux-gnu-objdump -d $B --no-show-raw-insn --disassemble=$F | head -90
ls build/game-code/whole-game-program/objects | head -3
ls build/cache/ | head
