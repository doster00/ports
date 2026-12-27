#!/bin/bash
# Do Git Bash: copia o port e os dados (do usuário) para o R36S. NÃO para o ES nem abre o jogo; não troca binário com o jogo aberto.
# Uso: LF_HOST=ark@IP bash scripts/instalar-r36s.sh
set -e
H=${LF_HOST:?defina LF_HOST=ark@IP (confirme o IP em DEVICES.local.md)}; D=/roms/ports/lonefungus; cd "$(dirname "$0")/.."
ssh $H "pgrep -x lonefungus-nx >/dev/null && { echo 'jogo aberto: feche antes'; exit 1; }; df -h /roms | tail -1; mkdir -p $D/bin $D/data/shaders $D/saves"
scp -q build/bin/lonefungus-nx $H:$D/bin/lonefungus-nx.new
ssh $H "cd $D/bin; [ -f lonefungus-nx ] && cp lonefungus-nx lonefungus-nx.before-last; mv lonefungus-nx.new lonefungus-nx"
scp -q dist/LoneFungus.sh $H:/roms/ports/; scp -q dist/test/run-r36s.sh dist/test/inject.py $H:$D/
scp -q build/guest/*.seg $H:$D/data/; scp -q build/shaders/*.glsl $H:$D/data/shaders/
A=$(stat -c %s gamedata/switch/romfs.section); B=$(ssh $H "stat -c %s $D/data/romfs.section 2>/dev/null || echo 0")
[ "$A" = "$B" ] || scp gamedata/switch/romfs.section $H:$D/data/
ssh $H "sha256sum $D/bin/lonefungus-nx | cut -c1-16; ls -la $D/data | head -20"; sha256sum build/bin/lonefungus-nx | cut -c1-16
