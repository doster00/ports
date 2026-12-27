#!/bin/bash
# Extrai ExeFS + RomFS do Primal Planet (base + v65536, NSZ) com o nx_extract e o prod.keys do Switch do usuário (~/sw/keys). Não imprime chaves.
set -e
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
N="PASTA-DO-JOGO"
BASE="$N/Primal Planet [010083A02515A000][v0] (0.44 GB).nsz"; UPD="$N/Primal Planet [010083A02515A800][v65536] (0.08 GB).nsz"
OUT=/mnt/d/Projetos/ports/primalplanet/gamedata/v65536
NSP=/mnt/d/Projetos/ports/primalplanet/gamedata/nsp; mkdir -p "$NSP"
T=/mnt/d/Projetos/claude/tools/switch
[ -s "$NSP/base.nsp" ] || python3 -I $T/nsz2nsp.py "$BASE" "$NSP/base.nsp"
[ -s "$NSP/upd.nsp" ] || python3 -I $T/nsz2nsp.py "$UPD" "$NSP/upd.nsp"
python3 -I $T/swpkg.py nsp "$NSP/base.nsp" --hash | tail -8; python3 -I $T/swpkg.py nsp "$NSP/upd.nsp" --hash | tail -8
BASE="$NSP/base.nsp"; UPD="$NSP/upd.nsp"
F() { grep -v -i -E '[0-9a-f]{32}'; }
echo "== chaves"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys --keys "$BASE" "$UPD" 2>&1 | F | tail -8
echo "== conteudos"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys --contents "$BASE" "$UPD" 2>&1 | F | tail -20
if [ "$1" = go ]; then
  rm -rf "$OUT"; mkdir -p "$OUT"
  echo "== extração"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys "$BASE" "$UPD" "$OUT" 2>&1 | F | tail -25
  find "$OUT" -maxdepth 2 | head -30; du -sh "$OUT"/*
fi
