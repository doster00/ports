#!/bin/bash
# WSL: joga a instalação do PC (~/gk/af-inst) no QEMU armv7 + llvmpipe. uso: emu.sh <LxA> <segundos> <tag> "<UA_INPUT_SCRIPT>" [intervalo das capturas] [VAR=val ...]
# KEEP=1 mantém data/ (saves). Capturas em captures/<tag>/ (PNG). Nome do contêiner: af-<tag>
S=/mnt/d/Projetos/ports/arafell; G=~/gk/af-inst/arafell; WH=$1; T=$2; TAG=$3; INP=$4; EV=${5:-20}; shift 5
R=~/gk/af-emu/$TAG; [ -n "$KEEP" ] || rm -rf $R; mkdir -p $R $S/captures/$TAG; rm -f $R/shot-*.ppm $R/ua_host
for v in "$@"; do export "$v"; done
[ -d $R/lib ] || cp -r $G/lib $R/
ln -sfn /zip/plugins.map $R/plugins.map 2>/dev/null
export EMU_ROOT=$R EMU_ZIP=$G EMU_HOSTBIN=~/gk/pmu-armhf/runtime/host/out EMU_NAME=af-$TAG ANDROID_WINDOW_SIZE=$WH
export UA_PAD_NAME='Xbox Wireless Controller' UA_KEYMAP=select:back UA_FPS=10; [ -n "$INP" ] && export UA_INPUT_SCRIPT="$INP"
( while sleep $EV; do touch $R/shot.req 2>/dev/null; done ) & L=$!
bash ~/gk/pmu-armhf/tools/emu/emu.sh emu.log $T; kill $L
cp $R/emu.log $S/experiments/emu-$TAG.log
~/gk/venv/bin/python - $R $S/captures/$TAG <<'P'
import sys, glob, os
from PIL import Image
for f in sorted(glob.glob(sys.argv[1] + '/shot-*.ppm'), key=os.path.getmtime): Image.open(f).save(sys.argv[2] + '/' + os.path.basename(f)[:-4] + '.png'); print(os.path.basename(f), end=' ')
P
echo; tail -3 $R/emu.log | cut -c1-300
