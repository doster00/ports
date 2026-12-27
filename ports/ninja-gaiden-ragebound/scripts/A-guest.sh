#!/bin/bash
# Fase A: romfs.section (pasta mesclada) + segmentos + contratos em build/guest. Dados do jogo: nunca distribuir.
set -euo pipefail
P=/mnt/d/Projetos/ports/ninjagaiden
S=$P/src/ng-nx; G=$P/build/guest
mkdir -p $G
[ -s $G/romfs.section ] || python3 $S/mkromfs.py $P/gamedata/romfs $G/romfs.section
python3 $S/verify-romfs.py $G/romfs.section $P/gamedata/romfs
python3 $S/prepare-bc.py $P/gamedata/exefs $G/romfs.section $G
python3 $S/gfx-contract.py $P/gamedata/exefs $G
touch $G/nvn_state_helpers.inc
ls -la $G
