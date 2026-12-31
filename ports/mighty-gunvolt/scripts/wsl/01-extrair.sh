#!/bin/bash
# Extrai ExeFS/RomFS do NSP do próprio usuário com as chaves do console dele. Não imprime chaves.
set -e
NSP="/mnt/c/Users/usuario/Downloads/Mighty Gunvolt/Mighty Gunvolt [01008C001F324000][v0].nsp"
OUT=/mnt/d/Projetos/ports/mightygunvolt-nx/gamedata
mkdir -p "$OUT"
DOTNET_ROOT=$HOME/.dotnet ~/.dotnet/dotnet ~/sw/nx_extract/nx_extract.dll ~/sw/keys/prod.keys "$NSP" - "$OUT" 2>&1 | grep -v -i -E "key|[0-9a-f]{32}" | tail -20
find "$OUT" -maxdepth 2 | head -40; du -sh "$OUT"/*
