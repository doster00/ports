#!/bin/bash
# Crypt Custodian: de gamedata/switch/{ExeFS,romfs} (saída do preparar-switch.sh) aos dados do runtime:
# build/guest (segmentos + cabeçalhos) e gamedata/switch/romfs.section. Dados do jogo: nunca distribuir.
set -e
P=/mnt/d/Projetos/ports/crypt-custodian
O=$P/gamedata/switch
[ -f "$O/romfs.section" ] || python3 -I $P/src/tools/mkromfs.py "$O/romfs" "$O/romfs.section"
python3 -I $P/src/tools/prepare.py "$O/ExeFS" "$O/romfs.section" "$P/build/guest"
