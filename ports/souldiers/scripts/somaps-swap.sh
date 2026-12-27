#!/bin/bash
# WSL: somaps-swap.sh <apk-base> <saida.apk>: compila so o SoMaps.dll (src/somaps) e o troca no APK, sem refazer o asmpatch (23/12/2026)
set -e
S=/mnt/d/Projetos/ports/souldiers; W=$HOME/gk/so-asmpatch; M=$HOME/gk/souldiers-gog/Souldiers_Data/Managed; D=$HOME/.dotnet/dotnet
cp $S/src/somaps/So{Maps,Perf,Loc,Fx,Jit,Cctors}.cs $W/somaps/; cd $W/somaps; mkdir -p out
$D "$(ls -d $HOME/.dotnet/sdk/8*/Roslyn/bincore/csc.dll | tail -1)" -noconfig -nostdlib -target:library -unsafe -optimize+ -deterministic -debug- -nologo \
  -r:$W/corlib/mscorlib.dll -r:$W/corlib/netstandard.dll -r:$W/corlib/System.Core.dll -r:$W/corlib/System.dll -r:$M/UnityEngine.CoreModule.dll -r:$M/Unity.RenderPipelines.Universal.Runtime.dll -r:$M/Unity.RenderPipelines.Core.Runtime.dll -r:$M/UnityEngine.AnimationModule.dll -r:$M/UnityEngine.InputLegacyModule.dll -r:$M/Assembly-CSharp.dll -r:$M/Unity.Addressables.dll -r:$M/Unity.ResourceManager.dll -out:out/SoMaps.dll SoMaps.cs SoPerf.cs SoLoc.cs SoFx.cs SoJit.cs SoCctors.cs
python3 $S/scripts/swap-dll.py $1 $HOME/gk/so-new.apk out/SoMaps.dll; mv $HOME/gk/so-new.apk $2; sha256sum $2 out/SoMaps.dll
