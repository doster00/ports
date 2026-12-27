#!/bin/bash
# Lone Fungus: ExeFS/romfs extraídos (extrair.sh) -> build/guest + romfs.section. Dados do jogo: nunca distribuir.
set -e
P=/mnt/d/Projetos/ports/lonefungus; O=$P/gamedata/switch
[ -f "$O/romfs.section" ] || python3 -I $P/src/tools/mkromfs.py "$O/romfs" "$O/romfs.section"
python3 -I $P/src/tools/prepare.py "$O/ExeFS" "$O/romfs.section" "$P/build/guest"
