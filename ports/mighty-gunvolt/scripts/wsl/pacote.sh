#!/bin/bash
# pacote.sh <versão>: dist/MightyGunvolt-<versão>.zip (sem dados do jogo) e dist/MightyGunvolt-<versão>-source.zip.
# Ex.: pacote.sh test01. TESTAR=1 roda o preparar_dados.py na cópia local e compara com build/guest.
set -e; V=${1:?versão, ex.: test01}; P=/mnt/d/Projetos/ports/mightygunvolt-nx; T=$(mktemp -d); G=$T/p/mightygunvolt
mkdir -p $G/{bin,data,saves,licenses,ferramentas}
cp $P/port/MightyGunvolt.sh $T/p/; cp -r $P/port/mightygunvolt/* $G/
aarch64-linux-gnu-strip -o $G/bin/mgv-nx $P/build/bin/mgv-nx
cp $P/console/{defaults.env,session.sh,exitwatch.py,NEXTOSSETTINGS.txt} $G/
cp $P/src/mgv-nx/{prepare,mkromfs}.py /mnt/d/Projetos/claude/tools/switch/swpkg.py $G/ferramentas/
sed -i 's#sys.path.insert(0, .*#sys.path.insert(0, str(Path(__file__).resolve().parent))#' $G/ferramentas/prepare.py
M=$(sha256sum $P/gamedata/ExeFS/main | cut -c1-64); sed -i "s/@MAIN@/$M/" $G/ferramentas/preparar_dados.py
cp /usr/share/common-licenses/GPL-3 $G/licenses/GPL-3.0.txt; cp $P/src/mgv-nx/third_party/lz4/LICENSE $G/licenses/LZ4.txt
cp $HOME/re1-hd-work/RE1-Remake-Recomp/framework/third_party/spirv-cross/LICENSE $G/licenses/SPIRV-Cross.txt
cp $HOME/work/rexsdk-host/rexglue-sdk/thirdparty/glslang/LICENSE.txt $G/licenses/glslang.txt
sed -i "s/@NN@/$V/; s#@DATA@#$(date +%d/%m/%Y)#" $G/README-LEIAME.txt; echo "$V" > $G/VERSION
touch $G/data/COLOQUE-OS-DADOS-AQUI.txt $G/saves/.keep
python3 /mnt/d/Projetos/claude/tools/device/portmenu/stage.py $T/p mightygunvolt "Mighty Gunvolt" $V "#3f7fd9" \
  --logs log.txt log.prev.txt menu.txt port.env --keep data saves shader-cache port.env keepes menu.cfg
for f in $(find $T/p -name '*.sh' -o -name '*.py' -o -name '*.env' -o -name '*.txt'); do ! grep -q $'\r' "$f" || { echo "CRLF: $f"; exit 1; }; done
rm -f $P/dist/MightyGunvolt-$V*.zip; (cd $T/p && zip -qr $P/dist/MightyGunvolt-$V.zip .)
mkdir -p $T/s/mightygunvolt/scripts; cp -r $P/src $P/port $P/console $T/s/mightygunvolt/; cp -r $P/scripts/wsl $T/s/mightygunvolt/scripts/
rm -rf $T/s/mightygunvolt/src/mgv-nx/__pycache__; cp -r $G/licenses $T/s/mightygunvolt/
grep -rlI brun[o] $T/s | xargs -r sed -i 's#/home/brun[o]#/home/USER#g; s#/Users/brun[o]#/Users/USER#g'
! grep -rqi "brun[o]" $T/p $T/s || { echo 'nome pessoal no pacote'; exit 1; }
(cd $T/s && zip -qr $P/dist/MightyGunvolt-$V-source.zip .)
echo "== conferindo dados de jogo"
for z in $P/dist/MightyGunvolt-$V*.zip; do ls -la $z; unzip -l $z | grep -iE "\.seg$|romfs\.section$|\.nsp|\.xci|prod\.keys|\.nss$|mgv_save|nvn-mgv" && echo "PROIBIDO" || echo limpo; done
unzip -l $P/dist/MightyGunvolt-$V.zip
if [ -n "${TESTAR:-}" ]; then
  python3 $G/ferramentas/preparar_dados.py $P/gamedata/ExeFS $P/gamedata/RomFS $T/out | tail -2
  for f in $T/out/*; do b=$(basename $f); o=$P/build/guest/$b; [ $b = romfs.section ] && o=$P/build/run/romfs.section; cmp $f $o && echo "igual $b"; done
fi
rm -rf $T
