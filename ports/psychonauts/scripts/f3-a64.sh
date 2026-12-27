#!/bin/bash
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
export PYTHONPATH=.:build/recomp-deps TMPDIR=$W/build/tmp
T0=$(date +%s)
python3 /mnt/d/Projetos/ports/psychonauts/scripts/a64_gpu_build.py > logs/a64-build.log 2>&1
echo "rc=$? em $(( $(date +%s)-T0 )) s" >> logs/a64-build.log
tail -25 logs/a64-build.log
