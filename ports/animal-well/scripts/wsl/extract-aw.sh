#!/bin/bash
# Extrai o ExeFS da 1.0.10 (base + v655360) com o nx_extract. Chaves do console do doster00 em ~/sw/keys (600), nunca impressas.
set -e
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
mkdir -p ~/sw/keys && chmod 700 ~/sw/keys
install -m 600 "/mnt/c/Users/usuario/OneDrive/Área de Trabalho/prod.keys" ~/sw/keys/prod.keys
N="/mnt/c/Users/usuario/Downloads/Animal Well [NSP]"
BASE="$N/Animal Well [010020D01AD24000][v0].nsp"; UPD="$N/Animal Well [010020D01AD24800][v655360].nsp"
OUT=/mnt/d/Projetos/ports/animal-well/gamedata/switch/v655360
echo "== checagem de chaves"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys --keys "$BASE" "$UPD" 2>&1 | grep -v -i -E '[0-9a-f]{32}' | tail -5
rm -rf "$OUT"; mkdir -p "$OUT"
echo "== extração"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys "$BASE" "$UPD" "$OUT" --code-only 2>&1 | grep -v -i -E '[0-9a-f]{32}' | tail -25
find "$OUT" -maxdepth 3 | head -30
