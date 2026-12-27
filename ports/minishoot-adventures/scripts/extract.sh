#!/bin/bash
# Extrai ExeFS + RomFS do Minishoot' Adventures (Switch, base v0 + update v393216, NSZ) com o nx_extract e o prod.keys
# do Switch do usuário (~/sw/keys). Não imprime chaves. Uso: extract.sh [go]
set -e
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
N="PASTA-DO-JOGO"
BASE="$N/Minishoot Adventures [010039F01FF3A000][v0] (0.27 GB).nsz"; UPD="$N/Minishoot Adventures [010039F01FF3A800][v393216] (0.16 GB).nsz"
OUT=/mnt/d/Projetos/ports/minishootadventure/gamedata/v393216
NSP=/mnt/d/Projetos/ports/minishootadventure/gamedata/nsp; mkdir -p "$NSP"
T=/mnt/d/Projetos/claude/tools/switch
[ -s "$NSP/base.nsp" ] || python3 -I $T/nsz2nsp.py "$BASE" "$NSP/base.nsp"
[ -s "$NSP/upd.nsp" ] || python3 -I $T/nsz2nsp.py "$UPD" "$NSP/upd.nsp"
python3 -I $T/swpkg.py nsp "$NSP/base.nsp" --hash | tail -8; python3 -I $T/swpkg.py nsp "$NSP/upd.nsp" --hash | tail -8
BASE="$NSP/base.nsp"; UPD="$NSP/upd.nsp"
F() { grep -v -i -E '[0-9a-f]{32}'; }
echo "== conteudos"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys --contents "$BASE" "$UPD" 2>&1 | F | tail -20
if [ "$1" = go ]; then
  rm -rf "$OUT"; mkdir -p "$OUT"
  echo "== extração"; dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys "$BASE" "$UPD" "$OUT" 2>&1 | F | tail -25
  find "$OUT" -maxdepth 3 | head -40; du -sh "$OUT"/*
fi
