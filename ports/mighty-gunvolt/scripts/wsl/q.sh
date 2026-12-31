#!/bin/bash
# q.sh <tag> <segundos> [VAR=valor ...]: roda qemu-test.sh e resume o log (paradas, shaders, quadros).
T=$1; S=$2; shift 2
rm -rf ~/mgv/shader-miss
EW_TAG=$T EW_TAIL=1 bash /mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl/qemu-test.sh $S "$@" >/dev/null 2>&1
L=~/mgv/runs/$T/log.txt
echo "linhas $(wc -l < $L)"
grep -a -E "MGV_|EW_SHADERC|^STOP|MISS|NG_UNBOUND|EW_NULL|ERROR|error" $L | sort | uniq -c | sort -rn | head -${QN:-30} | cut -c1-260
grep -a -c "EW_GLSLC_COMPILE" $L | sed 's/^/compilados /'
grep -a -E "NVN_PROFILE frame|FRAME|present" $L | tail -3 | cut -c1-200
ls ~/mgv/runs/$T/shots | wc -l
