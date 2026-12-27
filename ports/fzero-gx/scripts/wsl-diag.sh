#!/bin/bash
# roda o jogo 15 s com a variável de diagnóstico $1 (ex. FZ_NOCULL=1) e mostra o que o renderizador registrou
bash /mnt/d/Projetos/ports/fzerogx/linux/build_linux.sh > /tmp/fzb.log 2>&1 || { tail /tmp/fzb.log; exit 1; }
mkdir -p ~/fzrun/cap && cd ~/fzrun && rm -f cap/*.ppm
env $1 FZ_SHADERS=$HOME/build/fzlinux-x86_64/shaders FZ_CAPTURE=300 FZ_CAPTURE_DIR=$PWD/cap FZ_LOG=$PWD/diag.log FZ_AUDIO=0 \
  timeout -s INT ${T:-15} ~/build/fzlinux-x86_64/fzerogx /mnt/d/Projetos/ports/fzerogx/gamedata/GFZE01.iso memcard_a.raw > /dev/null 2>&1
echo "== $1"; grep -E "gles: (estado|vértice|erro|quadro 300|quadro 600)" diag.log | cut -c1-330
