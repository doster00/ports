#!/bin/bash
# p-pacing.sh — v20: camp padrão com adaptive (referência) e com PSYNX_PACING=vblank, registro de refreshes por imagem.
cd /d/Projetos/ports/psychonauts
B=PSY_BIN=/roms/ports/psychonauts/psychonauts.aarch64.v20
bash scripts/o-camp.sh pa-adapt "$B PSYNX_PACING_LOG=1"
bash scripts/o-camp.sh pa-vblank "$B PSYNX_PACING=vblank PSYNX_PACING_LOG=1"
