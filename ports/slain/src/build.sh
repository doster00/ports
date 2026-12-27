#!/bin/bash
# build.sh plugin.cs Classe -> build/<Classe>.dll e build/Assembly-CSharp.<Classe>.dll
cd "$(dirname "$0")/.."; CSC=/c/Windows/Microsoft.NET/Framework64/v4.0.30319/csc.exe; M=work/slain/gamedata/game/Slain_Data/Managed; export MSYS_NO_PATHCONV=1
CEC=../foxnforests/donors/unity-5.6.4p2/Editor/Data/Managed/Mono.Cecil.dll
[ -f build/Mono.Cecil.dll ] || cp $CEC build/
[ -f build/weave.exe ] || $CSC /nologo /out:build/weave.exe /r:build/Mono.Cecil.dll "src\probe\Weave.cs"
$CSC /nologo /noconfig /nostdlib /optimize /target:library /out:build/$2.dll /r:$M/mscorlib.dll /r:$M/System.dll /r:$M/System.Core.dll /r:$M/UnityEngine.dll /r:$M/UnityEngine.UI.dll /r:$M/Assembly-CSharp.dll "${1//\//\\}" && build/weave.exe $M/Assembly-CSharp.dll build/$2.dll $2 build/Assembly-CSharp.$2.dll
