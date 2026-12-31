#!/bin/bash
# 3b-compilar-lto.sh: versao final do R36S. Precisa de build-a64 ja ligado (dele sai a lista de funcoes substituidas). Ao criar gancho novo: 3-compilar.sh a64 antes deste.
P=/mnt/d/Projetos/ports/hp1-xbox/src; G=~/hp1; B=$G/build-lto
L=$(df --output=avail -BG /mnt/c | tail -1 | tr -dc 0-9); [ "$L" -ge 10 ] || { echo "so $L GB livres no C:, paro"; exit 1; }
python3 $P/patch_generated.py $G/generated/game $G/generated/direto $G/build-a64/hp1 || exit 1
cmake -S $P -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release -DHP_DIRETO=ON -DCMAKE_TOOLCHAIN_FILE=$HOME/nsmbw/cross/aarch64-trixie.cmake >$G/cmake-lto.log 2>&1 || { tail -20 $G/cmake-lto.log; exit 1; }
time ninja -C $B -k 0 > $G/ninja-lto.log 2>&1; R=$?; grep -E "error|undefined|FAILED" $G/ninja-lto.log | sort | uniq -c | head -30
ls -la $B/hp1; echo "C: $(df --output=avail -BG /mnt/c | tail -1)"; [ $R = 0 ] || echo "COMPILACAO FALHOU"; exit $R
