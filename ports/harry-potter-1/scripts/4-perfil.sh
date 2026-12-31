#!/bin/bash
# 4-perfil.sh [seg]: gera ~/hp1/pgo/hp1.profdata no PC passando pelas 28 fases (HP_LEVELS); depois 3-compilar.sh a64 usa sozinho
set -e
P=/mnt/d/Projetos/ports/hp1-xbox/src; G=~/hp1; B=$G/build-pgo; mkdir -p $G/pgo; rm -f $G/pgo/*.profraw
cmake -S $P -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release -DHP_PGO=gen -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang > $G/cmake-pgo.log
nice ninja -C $B > $G/ninja-pgo.log 2>&1 || { tail -20 $G/ninja-pgo.log; exit 1; }
rm -rf $G/hdd-pgo; mkdir -p $G/hdd-pgo; cd $G  # sem salvamento: o roteiro conta com o menu de jogo novo
SDL_VIDEO_X11_FORCE_EGL=1 LLVM_PROFILE_FILE=$G/pgo/%p.profraw HP_W=320 HP_H=240 HP_AUDIO=0 HP_VSYNC=0 HP_SKIP=0 HP_MERGE=1 HP_LEVELS=${LEVELS:-todas:22} HP_SECS=${1:-720} HP_PAD="$(python3 -I $P/../scripts/pads.py ${1:-720} 14)" \
  timeout -k 60 $((${1:-720}+120)) xvfb-run -a -s "-screen 0 640x480x24" $B/hp1 $G/assets $G/hdd-pgo > $G/pgo/run.log 2>&1 || true
grep "teste:\|passos" $G/pgo/run.log | tail -3; ls -la $G/pgo
PD=$(ls /usr/lib/llvm-*/bin/llvm-profdata | tail -1); $PD merge -o $G/pgo/hp1.profdata $G/pgo/*.profraw; ls -la $G/pgo/hp1.profdata
