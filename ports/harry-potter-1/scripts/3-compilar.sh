#!/bin/bash
# 3-compilar.sh pc|a64 [linhas de erro]
P=/mnt/d/Projetos/ports/hp1-xbox/src; G=~/hp1
L=$(df --output=avail -BG /mnt/c | tail -1 | tr -dc 0-9); [ "$L" -ge 10 ] || { echo "so $L GB livres no C:, paro"; exit 1; }
python3 $P/patch_runtime.py ~/hp2/xb/xbrec/runtime $G/rt.new || exit 1
mkdir -p $G/rt; rsync -rc --delete $G/rt.new/ $G/rt/
B=$G/build-$1; T="-DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang"; [ "$1" = a64 ] && T="-DCMAKE_TOOLCHAIN_FILE=$HOME/nsmbw/cross/aarch64-trixie.cmake"
cmake -S $P -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release $T >$G/cmake-$1.log 2>&1 || { tail -20 $G/cmake-$1.log; exit 1; }
time ninja -C $B -k 0 > $G/ninja-$1.log 2>&1; R=$?; grep -E "error|undefined|FAILED|warning: unresolved" $G/ninja-$1.log | sort | uniq -c | head -${2:-60}
ls -la $B/hp1; echo "C: $(df --output=avail -BG /mnt/c | tail -1)"
[ $R = 0 ] || echo "COMPILACAO FALHOU"; exit $R
