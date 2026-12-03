#!/bin/bash
# uso: disfunc.sh <nome mangled> [regex filtro] -> desmonta a função da .so do jogo (cache em /tmp/rr-dis.txt)
SO=~/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so
[ -s /tmp/rr-dis.txt ] || aarch64-linux-gnu-objdump -d --no-show-raw-insn $SO 2>/dev/null > /tmp/rr-dis.txt
n=$(grep -n -F "<$1>:" /tmp/rr-dis.txt | head -1 | cut -d: -f1)
[ -z "$n" ] && { echo "não achei $1"; exit 1; }
awk -v s=$n 'NR>s && /^$/ {exit} NR>=s' /tmp/rr-dis.txt | { if [ -n "$2" ]; then grep -E "$2"; else cat; fi; }
