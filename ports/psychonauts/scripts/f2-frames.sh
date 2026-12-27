#!/bin/bash
# f2-frames.sh RUN QUADRO...  -> PNG em captures/fase2
R=$HOME/work/psychonauts-nx/build/runs/$1; shift
D=/mnt/d/Projetos/ports/psychonauts/captures/fase2
for f in "$@"; do python3 /mnt/d/Projetos/ports/psychonauts/scripts/ppm2png.py $R/frames/frame-$(printf %06d $f).ppm $D/$(basename $R)-$f.png; done
