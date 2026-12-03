#!/bin/bash
# Monta ~/sw/aw-port/ = port/ (lançador, run.sh) + dmhost + patched/ + spv/ (sem .orig). Com dados do jogo: só para o aparelho do doster00.
set -e
bash /mnt/d/Projetos/ports/animal-well/scripts/wsl/build-vk.sh 2>&1 | grep -E "FALHA|link rc|indefinidos"
P=~/sw/aw-port; rm -rf $P; mkdir -p $P
cp -r /mnt/d/Projetos/ports/animal-well/port/. $P/
cp ~/sw/dmvk/dmhost $P/animalwell/dmhost; cp ~/sw/dmvk/dmhost /mnt/d/Projetos/ports/animal-well/build/dmhost-vk
cp -r ~/sw/aw-patched $P/animalwell/patched
mkdir -p $P/animalwell/spv; cp ~/sw/aw-spv/*.spv ~/sw/aw-spv/*.json $P/animalwell/spv/ 2>/dev/null || true
chmod +x "$P/Animal Well.sh" $P/animalwell/run.sh $P/animalwell/dmhost
sha256sum $P/animalwell/dmhost; du -sh $P; ls $P/animalwell/spv | wc -l
tar -C $P -czf /mnt/d/Projetos/ports/animal-well/build/aw-port-com-dados.tgz .
