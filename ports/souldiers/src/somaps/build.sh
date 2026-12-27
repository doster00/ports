#!/bin/bash
# WSL: compila SoMaps.dll e um asmpatch (arm64 e x64) com o ajuste souldiers-maps, numa cópia da ferramenta: não toca no clone do pmunity.
set -e
S=/mnt/d/Projetos/ports/souldiers; W=$HOME/gk/so-asmpatch; export DOTNET_ROOT=$HOME/.dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1; D=$DOTNET_ROOT/dotnet
mkdir -p $W/corlib $W/somaps; rm -rf $W/asmpatch; cp -r $HOME/gk/pmu-armhf/tools/asmpatch $W/asmpatch; rm -rf $W/asmpatch/{out,obj,bin,test}
unzip -qoj $S/donors/donor-2019.4.32f1-mono-armv7.apk 'assets/bin/Data/Managed/mscorlib.dll' 'assets/bin/Data/Managed/netstandard.dll' 'assets/bin/Data/Managed/System.Core.dll' 'assets/bin/Data/Managed/System.dll' -d $W/corlib
cp $S/src/somaps/So{Maps,Perf,Loc,Fx,Jit,Cctors}.cs $W/somaps/; cp $S/src/somaps/Souldiers{Maps,Perf}.cs $W/asmpatch/src/Patches/
sed -i 's/^        new PlayMakerLoadLock(),/        new PlayMakerLoadLock(), new SouldiersMaps(), new SouldiersPerf(),/' $W/asmpatch/src/Patch.cs; grep -q SouldiersMaps $W/asmpatch/src/Patch.cs
# unity-object-null: o CompareBaseObjects do 2019.4 tem outra forma com os mesmos testes (ambos nulos; um nulo e o outro sem ponteiro; mesma referencia)
python3 - $W/asmpatch/src/Patches/UnityObjectNull.cs <<'P'
import sys; p=sys.argv[1]; s=open(p).read(); a='var bad = want.Where(w => Shape(w.M) != w.Shape)'; assert s.count(a)==1
n='a0 null ceq s0 a1 null ceq s1 l1 l0 ?and s2 l2 bf>17 1 ?stloc.3 br>42 l1 ?stloc.s ?ldloc.s bf>27 a0 call:IsNativeObjectAlive 0 ceq ?stloc.3 br>42 l0 ?stloc.s ?ldloc.s bf>37 a1 call:IsNativeObjectAlive 0 ceq ?stloc.3 br>42 a0 a1 ceq ?stloc.3 br>42 ?ldloc.3 ret'
open(p,'w').write(s.replace(a,'var bad = want.Where(w => Shape(w.M) != w.Shape && !(w.M == cmp && Shape(w.M) == "'+n+'"))'))
P
cd $W/somaps; M=$HOME/gk/souldiers-gog/Souldiers_Data/Managed; mkdir -p out
$D "$(ls -d $DOTNET_ROOT/sdk/8*/Roslyn/bincore/csc.dll | tail -1)" -noconfig -nostdlib -target:library -unsafe -optimize+ -deterministic -debug- -nologo \
  -r:$W/corlib/mscorlib.dll -r:$W/corlib/netstandard.dll -r:$W/corlib/System.Core.dll -r:$W/corlib/System.dll -r:$M/UnityEngine.CoreModule.dll -r:$M/Unity.RenderPipelines.Universal.Runtime.dll -r:$M/Unity.RenderPipelines.Core.Runtime.dll -r:$M/UnityEngine.AnimationModule.dll -r:$M/UnityEngine.InputLegacyModule.dll -r:$M/Assembly-CSharp.dll -r:$M/Unity.Addressables.dll -r:$M/Unity.ResourceManager.dll -out:out/SoMaps.dll SoMaps.cs SoPerf.cs SoLoc.cs SoFx.cs SoJit.cs SoCctors.cs
cd $W/asmpatch; sed -i 's/^"\$DOTNET" build/true || &/' build.sh
$D build asmpatch.csproj -c Release -o out/any -v q 2>&1 | grep -E "error|Elapsed"
PATH=$DOTNET_ROOT:$PATH DOTNET=$D bash build.sh || true
mkdir -p $S/build/tools; cp $W/somaps/out/SoMaps.dll $W/asmpatch/out/linux-arm64/asmpatch $S/build/tools/; ls -la $S/build/tools
rm -rf $W/test; $D $W/asmpatch/out/any/asmpatch.dll --with=souldiers-maps,souldiers-perf $HOME/gk/souldiers-gog/Souldiers_Data/Managed $W/test | grep -i "souldiers\|fail\|SoLoc"
PATH=$PATH:$DOTNET_ROOT/tools ilspycmd -t InputManager $W/test/Assembly-CSharp.dll -r $M -r $W/somaps/out | grep -nE "SoPerf" -B3 -A3
PATH=$PATH:$DOTNET_ROOT/tools ilspycmd -t UnityEngine.Rendering.Universal.Internal.PostProcessPass $W/test/Unity.RenderPipelines.Universal.Runtime.dll -r $M -r $W/somaps/out | grep -n "SoPerf"
PATH=$PATH:$DOTNET_ROOT/tools ilspycmd -t UnityEngine.Experimental.Rendering.Universal.Render2DLightingPass $W/test/Unity.RenderPipelines.Universal.Runtime.dll -r $M -r $W/somaps/out | grep -n "for (int\|SoPerf\|sortingLayerRange =\|num3 *=\|i = " 
cp $W/test/Unity.RenderPipelines.Universal.Runtime.dll $S/build/tools/
