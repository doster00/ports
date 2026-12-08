#!/bin/bash
# Envia host, NSOs, shaders e RomFS ao R36S (dados do jogo: só no cartão do usuário, nunca distribuir). Uso: enviar-r36s.sh <ip> [romfs]
H=ark@${1:?ip}; P=/d/Projetos/ports/torchlight2; D=/roms/ports/torchlight2
ssh $H "mkdir -p $D/bin $D/nvn $D/spv"
scp -q $P/build/bin/tl-nvn $H:$D/bin/ && echo host ok
tar -C $P/build/nvn -cf - patched | ssh $H "tar -C $D/nvn -xf -" && echo nso ok
tar -C $P/build/nvn/spv -cf - . | ssh $H "rm -rf $D/spv; mkdir -p $D/spv; tar -C $D/spv -xf -" && echo spv ok
if [ "$2" = romfs ]; then tar -C $P/gamedata/switch -cf - romfs | ssh $H "tar -C $D -xf -" && echo romfs ok; fi
ssh $H "du -sh $D/*"
