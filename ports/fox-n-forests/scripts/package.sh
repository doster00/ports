#!/bin/bash
# Uso: package.sh <pasta dos doadores> <saida>   (WSL). Regenera com port new e empacota.
set -e
export PMUNITY_REPO=$HOME/gk/pmu-fox PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
PMU=$HOME/gk/target-pmu-fox/release/pmu; OLD=$HOME/gk/pmu-armhf
P=/mnt/d/Projetos/ports/foxnforests; B=$HOME/gk/ports/foxnforests-src
D=${1:-$HOME/fox/donors-teste}; O=${2:-$HOME/fox/out}
[ -f $P/src/pmu-port/port.toml ] || { mkdir -p $P/src/pmu-port; sed -i 's/^porter = \[\]/porter = ["doster00"]/' $B/foxnforests/port.toml; cp $B/foxnforests/port.toml $P/src/pmu-port/; }
cp $P/src/pmu-port/port.toml $B/foxnforests/port.toml
cd $B; $PMU port new foxnforests --data $HOME/fox/gog/data/noarch/game >/tmp/fox-new.log 2>&1 || { cat /tmp/fox-new.log; exit 1; }
mkdir -p $O
$PMU port package foxnforests --out $O --donors $D --runtime $OLD --ua-host $OLD/runtime/host/out/ua_host --pmu $OLD/tools/port/out/pmu --no-build
ls -la $O; unzip -l $(ls $O/*.zip | head -1)
