#!/bin/bash
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH"; export DOTNET_ROOT="$HOME/.dotnet"
M=/mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data/Managed
mkdir -p ~/um/decomp && cd ~/um/decomp
ilspycmd -t FMOD.VERSION "$M/FMOD.Unity.dll" 2>&1 | grep -iE "number|const" | head
grep -aoE 'FMOD_[A-Z_]*VERSION[A-Z_]*|version [0-9.]+' /mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data/Plugins/libfmodstudio.so | sort -u | head
