#!/bin/bash
# vaigl.sh <segundos> [VAR=val...]   compila para PC e, se der certo, roda com imagem (pcgl.sh) e converte as capturas para PNG em shots/
D=/mnt/d/Projetos/ports/hp1-xbox/scripts; bash $D/3-compilar.sh pc 20 > ~/hp1/vai.log 2>&1 || { tail -25 ~/hp1/vai.log; exit 1; }
bash $D/pcgl.sh "$@"
cd ~/hp1/shots && ls *.ppm >/dev/null 2>&1 && montage $(ls *.ppm | sort -V | tail -24) -tile 4x -geometry 320x240+2+2 -set label '%f' $HOME/hp1/shots/folha.png && ls | tail -3
