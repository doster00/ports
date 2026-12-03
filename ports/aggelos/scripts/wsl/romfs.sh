#!/bin/bash
# Aggelos: extrai o RomFS (base + atualização) em gamedata/switch/aggelos/romfs. Dados do jogo: nunca distribuir.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
N="/mnt/c/Users/usuario/Downloads/Aggelos [NSP]"
O=/mnt/d/Projetos/ports/aggelos/gamedata/switch/aggelos
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
B="$N/Aggelos [010004D00A9C0000][v0].nsp"; U="$N/Aggelos [010004D00A9C0800][v131072].nsp"
$X "$B" "$U" "$O/manifest" --manifest 2>&1 | hide | tail -8
ls -la "$O/manifest" 2>/dev/null | head
rm -rf "$O/romfs-x"; mkdir -p "$O/romfs-x"
$X "$B" "$U" "$O/romfs-x" 2>&1 | hide | tail -12
find "$O/romfs-x" -type f | wc -l
du -sh "$O/romfs-x"
