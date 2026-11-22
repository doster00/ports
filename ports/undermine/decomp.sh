#!/bin/bash
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH"; export DOTNET_ROOT="$HOME/.dotnet"
M=/mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data/Managed
mkdir -p ~/um/decomp && cd ~/um/decomp
[ -d um ] || ilspycmd -p -o um "$M/UnderMine.dll" > /dev/null 2>&1
echo "== arquivos com Steamworks:"; grep -rl "Steamworks\.\|SteamUtils\|SteamAPI\|SteamUser\|SteamFriends\|SteamUserStats" um --include=*.cs | head -40
echo "== Game.LoadCoroutine:"
f=$(grep -rl "class Game\b" um --include=*.cs | head -1); echo "$f"
grep -n "IEnumerator LoadCoroutine" -A60 "$f" | head -90
echo "== SteamManager / Initialized:"
grep -rn "SteamAPI.Init\|Initialized\b" um --include=*.cs | grep -i steam | head -20
