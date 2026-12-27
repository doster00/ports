#!/bin/bash
# WSL: roda o setup do pacote (dist/souldiers.zip) no PC com as ferramentas x86 e deixa o port instalado em ~/gk/so-inst/souldiers.
# uso: pc-setup.sh   (os valores lowmem_* viram os normais, como num aparelho de 1 GB)
set -e
S=/mnt/d/Projetos/ports/souldiers; I=$HOME/gk/so-inst; G=$I/souldiers
rm -rf $I; mkdir -p $I; unzip -q $S/dist/souldiers.zip -d $I
cp -r $HOME/gk/souldiers-gog/Souldiers_Data $G/gamedata/
cp $HOME/gk/target-pmu-lastarmhf/release/pmu $G/setup/pmu; cp $HOME/gk/portmaster-unity/tools/hlslcc/out/pmhlslcc $G/setup/pmhlslcc
sed -i 's/"lowmem_block"/"block"/; s/"lowmem_scale"/"scale"/; s/"lowmem_pcm_budget_mb"/"pcm_budget_mb"/' $G/setup/convert.json
cat $G/setup/convert.json; ls -la $G/setup; file $G/setup/asmpatch 2>/dev/null
export QEMU_LD_PREFIX=/usr/aarch64-linux-gnu PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
# libz.so.1 arm64 (copiada do console) em ~/gk/arm64-lib, para o asmpatch rodar no qemu
export LD_LIBRARY_PATH=$HOME/gk/arm64-lib
$G/setup/asmpatch 2>&1 | head -3 || true
export GAMEDIR=$G DEVICE_ARCH=aarch64 controlfolder=$I
t=$(date +%s); rc=0; bash $G/setup/patchscript > $S/experiments/pc-setup.log 2>&1 || rc=$?
echo "rc=$rc em $(( $(date +%s)-t )) s"; grep -vE 'bundle rewritten' $S/experiments/pc-setup.log | grep -iE "souldiers-maps|sounds:|audio:|fail|error|SoMaps|finished" | cut -c1-260
[ -f $G/.setup_done ] || { tail -20 $S/experiments/pc-setup.log; exit 1; }
cd $I && tar cf $S/build/inst.tar souldiers && ls -la $S/build/inst.tar
