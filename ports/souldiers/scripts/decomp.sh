#!/bin/bash
export DOTNET_ROOT=$HOME/.dotnet PATH=$HOME/.dotnet:$HOME/.dotnet/tools:$PATH
M=~/gk/souldiers-gog/Souldiers_Data/Managed; O=~/gk/decomp/souldiers; mkdir -p $O
[ -f $O/souldiers.csproj ] || ilspycmd -p -o $O -r $M $M/Assembly-CSharp.dll 2>&1 | tail -3
cd $O; find . -name '*.cs' | wc -l
echo "--- resolucao/fps/vsync"; grep -rnE "SetResolution|targetFrameRate|vSyncCount|fixedDeltaTime *=" --include=*.cs . | grep -v -E "PlayMaker|UnityEngine.UI.Ext" | head -40
echo "--- plataforma"; grep -rnE "Application\.platform|RuntimePlatform\." --include=*.cs . | grep -v -iE "rewired|PlayMaker|UI.Extensions" | head -30
echo "--- loja"; grep -rnlE "Galaxy\.Api|Steamworks|XInputDotNetPure" --include=*.cs . | head -30
echo "--- rendertextures"; grep -rnE "new RenderTexture\(|GetTemporary\(" --include=*.cs . | head -20
echo "--- video"; grep -rnE "VideoPlayer|\.webm" --include=*.cs . | grep -v PlayMaker | head -20
