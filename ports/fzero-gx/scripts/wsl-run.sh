#!/bin/bash
mkdir -p ~/fzrun/cap && cd ~/fzrun && rm -f cap/*.ppm
FZ_SHADERS=$HOME/build/fzlinux-x86_64/shaders FZ_CAPTURE=${CAP:-60} FZ_CAPTURE_DIR=$PWD/cap FZ_LOG=$PWD/fzerogx.log timeout -s INT ${T:-40} ~/build/fzlinux-x86_64/fzerogx /mnt/d/Projetos/ports/fzerogx/gamedata/GFZE01.iso memcard_a.raw > run.out 2>&1
echo "exit=$?"; tail -5 run.out; wc -l fzerogx.log; grep -vE "^.{0,30}(vi:|gx display|ax:|mem:|state:)" fzerogx.log | head -40; grep -E "state:|vi:" fzerogx.log | tail -3 | cut -c1-300
