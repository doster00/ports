#!/bin/bash
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH"; export DOTNET_ROOT="$HOME/.dotnet"
M=/mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data/Managed
cd ~/um/decomp
[ -s all.il ] || ilspycmd --il "$M/UnderMine.dll" > all.il 2>/dev/null
grep -n "GetServerRealTime" all.il | head
n=$(grep -n "GetServerRealTime" all.il | head -1 | cut -d: -f1)
sed -n "$((n-12)),$((n+8))p" all.il
# cabeçalho do método MoveNext que contém a chamada
awk -v n=$n 'NR<n && /\.method/ {m=NR} END{print m}' all.il | while read m; do sed -n "${m},$((m+12))p" all.il; done
