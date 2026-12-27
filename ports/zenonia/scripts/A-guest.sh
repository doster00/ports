#!/bin/bash
# Fase A: romfs.section + segmentos + contratos em build/guest. Dados do jogo: nunca distribuir.
set -euo pipefail
PY=$HOME/sw/venv-dm/bin/python   # tem o pacote zbic (main do Zenonia = ZBIC, SDK 22)
P=/mnt/d/Projetos/ports/zenonia
S=$P/src/zn-nx; G=$P/build/guest; X=$P/gamedata/switch
mkdir -p $G
[ -s $G/romfs.section ] || $PY $S/mkromfs.py $X/romfs $G/romfs.section
$PY $S/verify-romfs.py $G/romfs.section $X/romfs | tail -3
$PY $S/prepare-bc.py $X/ExeFS $G/romfs.section $G
$PY $S/gfx-contract.py $X/ExeFS $G
touch $G/nvn_state_helpers.inc
ls -la $G
