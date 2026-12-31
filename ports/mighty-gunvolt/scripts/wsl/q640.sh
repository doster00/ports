#!/bin/bash
# q640.sh <tag> <segundos> [VAR=...]: qemu mais rápido (640x480, llvmpipe 8 threads, sem diagnóstico IPC).
T=$1; S=$2; shift 2
EW_SCREEN=${EW_SCREEN:-640x480} bash /mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl/q.sh $T $S BC_DIAG=0 EW_STEP=${EW_STEP:-20} LP_NUM_THREADS=8 AGG_DISPLAY_W=640 AGG_DISPLAY_H=480 XX_RENDER_W=640 XX_RENDER_H=480 "$@"
