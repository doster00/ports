#!/bin/bash
# Extrai só os textos do port Titan Souls (NextOS) para leitura; APK/OBB (dados do jogo) ficam de fora. Senha do arquivo em $1.
O=/mnt/c/Users/usuario/AppData/Local/Temp/claude/1c0e685abaf23884/485e4869-c63b-47b3-8480-3ef21c30608d/scratchpad/nextos/ts
mkdir -p "$O"
7z e -y -bd -bso0 -p"$1" -o"$O" "/mnt/c/Users/usuario/Downloads/Titan Souls.7z" 'titansouls/README.md' 'titansouls/BUILD-PROVENANCE.txt' 'titansouls/port-env.sh' 'titansouls/NOTICE.md' 'titansouls/INSTALLATION.md' 'R36XBR.html' < /dev/null 2>&1 | tail -2
ls "$O"
