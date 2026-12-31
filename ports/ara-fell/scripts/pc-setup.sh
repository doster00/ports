#!/bin/bash
# WSL: roda o setup do pacote com as ferramentas x86; deixa o port instalado em ~/gk/af-inst/arafell e build/inst.tar
set -e
S=/mnt/d/Projetos/ports/arafell; I=$HOME/gk/af-inst; G=$I/arafell
rm -rf $I; mkdir -p $I; unzip -q "$(ls -t $S/dist/arafell-*.zip | head -1)" -d $I
cp -r $HOME/gk/arafell/game/"Ara Fell_Data" $G/gamedata/
cp $HOME/gk/target-pmu-arafell/release/pmu $G/setup/pmu; cp $HOME/gk/portmaster-unity/tools/hlslcc/out/pmhlslcc $G/setup/pmhlslcc
export QEMU_LD_PREFIX=/usr/aarch64-linux-gnu PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
export LD_LIBRARY_PATH=$HOME/gk/arm64-lib GAMEDIR=$G DEVICE_ARCH=aarch64 controlfolder=$I
t=$(date +%s); rc=0; bash $G/setup/patchscript > $S/experiments/pc-setup.log 2>&1 || rc=$?
echo "rc=$rc em $(( $(date +%s)-t )) s"; tail -40 $S/experiments/pc-setup.log | cut -c1-260
[ -f $G/.setup_done ] || exit 1
cd $I; ls -la $G; du -sh $G; tar cf $S/build/inst.tar arafell "Ara Fell.sh"; ls -la $S/build/inst.tar
