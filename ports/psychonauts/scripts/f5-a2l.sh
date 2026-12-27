#!/bin/bash
# f5-a2l.sh BIN SIMBOLO DESLOCAMENTO — endereço = símbolo + deslocamento, com addr2line e desmontagem
B=$1; base=$(aarch64-linux-gnu-nm $B | awk -v s=$2 '$3==s{print $1}')
a=$(printf "0x%x" $((0x$base + $3)))
echo "$2=0x$base -> $a"
aarch64-linux-gnu-addr2line -f -i -e $B $a
aarch64-linux-gnu-objdump -d --start-address=$((a-48)) --stop-address=$((a+8)) $B | tail -16
