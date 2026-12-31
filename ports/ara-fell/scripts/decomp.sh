#!/bin/bash
# WSL: descompila o Assembly-CSharp para ~/gk/arafell/src (só leitura, não distribuir)
export DOTNET_ROOT=$HOME/.dotnet PATH=$PATH:$HOME/.dotnet:$HOME/.dotnet/tools
cd ~/gk/arafell; mkdir -p src
M="game/Ara Fell_Data/Managed"
ls -la "$M" | awk '{print $5,$9,$10}' | grep -v UnityEngine | sort -rn | head -20
[ -d src/Assets.Scripts ] || ilspycmd -p -o src "$M/Assembly-CSharp.dll" 2>&1 | tail -3
find src -maxdepth 2 | head -60; find src -name '*.cs' | wc -l
