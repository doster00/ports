#!/bin/bash
# p-pacing2.sh — v20c (vblank medido com o swap dentro): camp padrão + capturas do título e do camp.
cd /d/Projetos/ports/psychonauts
bash scripts/o-camp.sh pc-vblank "PSY_BIN=/roms/ports/psychonauts/psychonauts.aarch64.v20c PSYNX_PACING=vblank PSYNX_PACING_LOG=1 PSYNX_FRAME_DIR=/home/ark/psytests/fr-pc PSYNX_FRAME_EVERY=500 PSYNX_FRAME_LIMIT=0"
mkdir -p captures/r36s/pc-vblank/frames
scp -q "ark@IP-DO-CONSOLE:/home/ark/psytests/fr-pc/frame-000500.ppm" "ark@IP-DO-CONSOLE:/home/ark/psytests/fr-pc/frame-004000.ppm" captures/r36s/pc-vblank/frames/
