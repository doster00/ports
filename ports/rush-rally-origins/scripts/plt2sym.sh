#!/bin/bash
# uso: plt2sym.sh <endereço hex do stub PLT> -> símbolo real (via GOT + relocações JUMP_SLOT)
SO=~/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so
a=$((16#${1#0x}))
got=$(aarch64-linux-gnu-objdump -d --no-show-raw-insn --start-address=$a --stop-address=$((a+16)) $SO 2>/dev/null | awk '/adrp/{split($0,x,"\t"); print x[3]}' | head -1)
page=$(aarch64-linux-gnu-objdump -d --no-show-raw-insn --start-address=$a --stop-address=$((a+16)) $SO 2>/dev/null | grep -E "adrp|ldr" | head -2)
echo "$page"
pg=$(echo "$page" | awk '/adrp/{print $(NF-1)}' | tr -d ,)
off=$(echo "$page" | awk '/ldr/{gsub(/[\]#]/,"",$NF); print $NF}')
slot=$(printf '%x' $((16#$pg + off)))
echo "GOT slot 0x$slot"
aarch64-linux-gnu-readelf -rW $SO 2>/dev/null | grep -i "^0*$slot " | head -2
