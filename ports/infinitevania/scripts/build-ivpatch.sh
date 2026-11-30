#!/bin/bash
# compila o ivpatch numa cópia no WSL e testa no Managed original do jogo
set -e
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH" DOTNET_ROOT="$HOME/.dotnet"
IV=/mnt/d/Projetos/ports/infinitevania
W=~/gk/ivpatch-build
rm -rf $W && mkdir -p $W/ivpatch
tr -d '\r' < $IV/patch/build.sh > $W/build.sh
cp $IV/patch/ivpatch/ivpatch.csproj $IV/patch/ivpatch/Program.cs $W/ivpatch/
BUILD=$W/out bash $W/build.sh 2>&1 | grep -v IL2104
M=~/gk/infinitevania/game/Infinitevania_Data/Managed
rm -rf /tmp/ivo && dotnet $W/ivpatch/out/any/ivpatch.dll $M /tmp/ivo; echo "exit $?"
D=/tmp/ivo/Assembly-CSharp.dll
ilspycmd -t SubtitleSizeManager $D 2>/dev/null | grep -A16 "void ivDisableSpareCameras"
ilspycmd -t PlayerController $D 2>/dev/null | grep -A4 "private void Start()"
sha256sum $D
cp $D $IV/build/wpatch/ivpatch-pc.dll
cp $W/out/ivpatch $IV/build/ivpatch-arm64
