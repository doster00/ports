#!/bin/bash
# descompila os métodos alterados por src/iv-perf.cs
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH" DOTNET_ROOT="$HOME/.dotnet"
D=/mnt/d/Projetos/ports/infinitevania/build/wpatch/out2/Assembly-CSharp.dll
ilspycmd -t SubtitleSizeManager "$D" 2>&1 | grep -A8 "void Update"
ilspycmd -t PerformanceLightsSettings "$D" 2>&1 | grep -A14 "void LateUpdate"
ilspycmd -t WarningsPanel "$D" 2>&1 | grep -c ivLoaded
