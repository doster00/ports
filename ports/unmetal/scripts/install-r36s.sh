#!/bin/bash
# Do Git Bash: instala o UnMetal no console (binário, launcher, scripts de teste e dados preparados da cópia do usuário).
# Dados do jogo (segmentos + romfs.section, ~560 MB) vão só para o cartão do próprio usuário; nunca para o zip.
# Uso: AGG_HOST=ark@<ip> scripts/install-r36s.sh
set -e
H=${AGG_HOST:-ark@${CONSOLE_IP}}
P=/d/Projetos/ports/unmetal
G=/roms/ports/unmetal
ssh $H "mkdir -p $G/bin $G/data $G/saves $G/reports"
scp -q $P/build/bin/unmetal-nx $H:$G/bin/
scp -q $P/dist/UnMetal.sh $H:/roms/ports/UnMetal.sh
scp -q $P/dist/test/run-test.sh $P/dist/test/inject.py $P/dist/test/port_clocks.py $H:$G/
# um fluxo só (exFAT + muitos arquivos é lento com scp)
tar -C $P/build/guest -cf - $(cd $P/build/guest && ls *.seg) | ssh $H "tar -C $G/data -xf -"
ssh $H "ls $G/data/romfs.section >/dev/null 2>&1 && [ \$(stat -c %s $G/data/romfs.section) = $(stat -c %s $P/gamedata/switch/romfs.section) ]" \
  || scp -q $P/gamedata/switch/romfs.section $H:$G/data/romfs.section
ssh $H "chmod +x $G/bin/unmetal-nx; sha256sum $G/bin/unmetal-nx; du -sh $G/data"
sha256sum $P/build/bin/unmetal-nx
