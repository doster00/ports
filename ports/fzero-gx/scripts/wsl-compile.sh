#!/bin/bash
cd ~/fzerogx/src
D=third_party/fzero-gx-decomp
for CC in /usr/bin/aarch64-linux-gnu-gcc /usr/bin/gcc; do
  T=$(basename $CC)
  FZ_CC=$CC python3 /mnt/d/Projetos/ports/fzerogx/linux/compile_game_linux.py --decomp $D --out ~/build/fzlinux-$T 2>&1 | tail -15
done
