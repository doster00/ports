#!/bin/bash
# WSL: título e primeira fala numa tela (QEMU, lento), pelo caminho SDL do console (o pbuffer ignora UA_RENDER_SIZE). uso: telas.sh <LxA> <tag> [VAR=val...]
S=/mnt/d/Projetos/ports/arafell; W=$1; TAG=$2; shift 2; IN="$(for i in $(seq 60 20 ${T:-560}); do printf '%s:a ' $i; done)"
rm -rf $S/captures/$TAG
bash $S/scripts/emu.sh $W ${T:-560} $TAG "$IN" 25 UA_EGL_PBUFFER=0 UA_DISPLAY=sdl UA_DISPLAY_WINDOW=$W EMU_ENV=SDL_ SDL_VIDEODRIVER=offscreen "$@"
