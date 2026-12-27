#!/bin/bash
# f5-frames.sh RUN [QUADRO...] -> PNG em captures/fase5 (sem quadros: todos)
R=$HOME/work/psychonauts-nx/build/runs/$1; shift
D=/mnt/d/Projetos/ports/psychonauts/captures/fase5; mkdir -p $D
if [ $# = 0 ]; then set -- $(ls $R/frames | sed -E 's/frame-0*([0-9]+)\.ppm/\1/'); fi
for f in "$@"; do python3 /mnt/d/Projetos/ports/psychonauts/scripts/ppm2png.py $R/frames/frame-$(printf %06d $f).ppm $D/$(basename $R)-$f.png; done
ls $D | tail -12
