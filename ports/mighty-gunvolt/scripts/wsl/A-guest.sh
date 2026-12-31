#!/bin/bash
# Fase A: romfs.section + segmentos + contratos em build/guest. Dados do jogo: nunca distribuir. Rodar no WSL.
set -euo pipefail
P=/mnt/d/Projetos/ports/mightygunvolt-nx; S=$P/src/mgv-nx; G=$P/build/guest; X=$P/gamedata
mkdir -p $G $P/build/run
R=$P/build/run/romfs.section
[ -s $R ] || python3 -I $S/mkromfs.py $X/RomFS $R
python3 -I $S/verify-romfs.py $R $X/RomFS | tail -3
python3 -I $S/prepare.py $X/ExeFS $R $G
python3 -I $S/gfx-contract.py $X/ExeFS $G
touch $G/nvn_state_helpers.inc
ls -la $G
