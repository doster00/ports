#!/bin/bash
# Aggelos: imagem crua do RomFS (base + atualização) para o runtime (romfs.section). Dados do jogo: nunca distribuir.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
N="/mnt/c/Users/usuario/Downloads/Aggelos [NSP]"
O=/mnt/d/Projetos/ports/aggelos/gamedata/switch/aggelos
$X "$N/Aggelos [010004D00A9C0000][v0].nsp" "$N/Aggelos [010004D00A9C0800][v131072].nsp" "$O/romfs.img" --romfs-image 2>&1 | grep -v -i -E '[0-9a-f]{32}' | tail -5
ls -la "$O/romfs.img"
