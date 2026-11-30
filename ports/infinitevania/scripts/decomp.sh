#!/bin/bash
# Descompila Assembly-CSharp do jogo (para estudo) e procura quem trata "qualquer botão".
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:/usr/bin:/bin" DOTNET_ROOT="$HOME/.dotnet"
O=~/gk/infinitevania/decomp
[ -d $O ] || ilspycmd -p -o $O ~/gk/infinitevania/game/Infinitevania_Data/Managed/Assembly-CSharp.dll >/dev/null 2>&1
cd $O || exit 1
grep -rl -E "anyKey|onAnyButtonPress|AnyButton|anyKeyDown|PressAnyButton|Warning" --include=*.cs . | head -30
