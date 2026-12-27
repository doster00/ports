#!/bin/bash
# WSL: make-test-apk.sh <saida.apk>: APK de teste com todos os DLLs como a instalacao os faz (hook do Galaxy, streaming-assets, asmpatch, CoreModule do doador), sem reconverter. Depois de src/somaps/build.sh
set -e
S=/mnt/d/Projetos/ports/souldiers; W=$HOME/gk/so-asmpatch; A="$HOME/.dotnet/dotnet $W/asmpatch/out/any/asmpatch.dll"; G=$HOME/gk/souldiers-gog/Souldiers_Data/Managed
rm -rf $W/{dm,dmo,final,game}; mkdir $W/dm; cp -r $G $W/game
for o in 1162476 1163136 1163264; do printf '\052' | dd of=$W/game/Assembly-CSharp.dll bs=1 seek=$o conv=notrunc 2>/dev/null; done
[ "$(sha256sum $W/game/Assembly-CSharp.dll | cut -d' ' -f1)" = 75223226393d9ee7eef9711cf5f55f31f7366bd5a9f35e05fda63356acbeb22d ]
unzip -qoj $S/donors/donor-2019.4.32f1-mono-armv7.apk 'assets/bin/Data/Managed/*.dll' -d $W/dm
$A --only=unity-object-null $W/dm $W/dmo | grep -v ^skip
$A --with=streaming-assets-all,souldiers-maps,souldiers-perf,playmaker-delayedquiet,imgui-no-layout $W/game $W/final | grep -E "fail|wrote|streaming"
python3 $S/scripts/swap-dll.py $S/build/Souldiers.apk $HOME/gk/so-new.apk $W/final/*.dll $W/somaps/out/SoMaps.dll $W/dmo/UnityEngine.CoreModule.dll
mv $HOME/gk/so-new.apk $1; sha256sum $1
