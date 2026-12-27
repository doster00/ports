#!/bin/bash
# Fontes finais dos shaders do jogo em ~/lf/shd (pelo qemu). Só estudo local; não distribuir.
mkdir -p ~/lf/shd; LF_TAG=shd bash /mnt/d/Projetos/ports/lonefungus/scripts/wsl/qemu-test.sh ${1:-25} AGG_SHADER_DUMP=$HOME/lf/shd >/dev/null 2>&1; ls ~/lf/shd | wc -l
for i in 001 002; do echo "== $i"; cat ~/lf/shd/$i-*; done
