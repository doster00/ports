#!/bin/bash
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH"; export DOTNET_ROOT="$HOME/.dotnet"
M=/mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data/Managed
cd ~/um/decomp
for a in Cocuy.Unity Colorful.Unity; do [ -d $a ] || ilspycmd -p -o $a "$M/$a.dll" >/dev/null 2>&1; done
echo "== RenderTexture em UnderMine.dll"
grep -rn "new RenderTexture\|RenderTexture.GetTemporary\|Graphics.Blit\|\.targetTexture\|GL.Clear\|DiscardContents\|RenderTexture.active" um --include=*.cs | head -40
echo "== Cocuy"
grep -rln "RenderTexture" Cocuy.Unity | head; grep -rn "new RenderTexture\|GetTemporary\|GL.Clear\|Graphics.Blit" Cocuy.Unity --include=*.cs | head -20
echo "== Colorful (efeitos usados)"
grep -rln "Colorful\." um --include=*.cs | head
