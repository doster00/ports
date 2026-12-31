#!/bin/bash
# pcgl.sh <segundos> [VAR=val...]   roda no PC com imagem (Xvfb, llvmpipe); capturas a cada 300 quadros em ~/hp1/shots e folha em shots/folha.png
G=~/hp1; T=$1; shift; rm -rf $G/shots; mkdir -p $G/shots $G/hdd
# o jogo salva sozinho e isso muda o menu do roteiro automatico: cada rodada comeca sem salvamento (guardado em ~/hp1/saves-teste); SAVE=1 mantem
if [ -z "$SAVE" ]; then S=$G/saves-teste/$(date +%s); mkdir -p $S; mv $G/hdd/E/UDATA/45410037/*/ $S/ 2>/dev/null; mv $G/hdd/Z/Saves $S/ 2>/dev/null; ls -dt $G/saves-teste/* | tail -n +6 | xargs -r rm -rf; fi
env SDL_VIDEO_X11_FORCE_EGL=1 HP_W=640 HP_H=480 HP_AUDIO=0 HP_VSYNC=0 HP_MERGE=0 HP_SECS=$T HP_SHOT="$G/shots:*${CADA:-300}" "$@" timeout -k 5 $((T+20)) xvfb-run -a -s "-screen 0 1920x1920x24" $G/build-pc/hp1 $G/assets $G/hdd > $G/run.log 2>&1; echo "rc=$?"
grep -v "^\[hp1\]" $G/run.log | cut -c1-240 | head -${LINHAS:-30}; grep "^\[hp1\]" $G/run.log | awk 'NR%8==1' | tail -${STATS:-20}
ls $G/shots | wc -l; ls $G/shots | head -3
