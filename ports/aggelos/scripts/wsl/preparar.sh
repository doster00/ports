#!/bin/bash
# Aggelos: do NSP (base + atualização 1.0.2) aos dados que o port usa, em build/guest e gamedata/.../romfs.section.
# Chaves: ~/sw/keys/prod.keys (do console do doster00, nunca impressas). Saída = dados do jogo: nunca distribuir.
# Depois: copiar build/guest/*.seg e gamedata/switch/aggelos/romfs.section para /roms/ports/aggelos/data/ no console.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
N="/mnt/c/Users/usuario/Downloads/Aggelos [NSP]"
P=/mnt/d/Projetos/ports/aggelos
O=$P/gamedata/switch/aggelos
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
rm -rf "$O/x"; mkdir -p "$O/x"
$X "$N/Aggelos [010004D00A9C0000][v0].nsp" "$N/Aggelos [010004D00A9C0800][v131072].nsp" "$O/x" 2>&1 | hide | tail -4
rm -rf "$O/ExeFS" "$O/romfs"; mv "$O/x/ExeFS" "$O/ExeFS"; mv "$O/x/RomFS" "$O/romfs"; rm -rf "$O/x"
python3 -I $P/src/tools/mkromfs.py "$O/romfs" "$O/romfs.section"
python3 -I $P/src/tools/prepare.py "$O/ExeFS" "$O/romfs.section" "$P/build/guest"
