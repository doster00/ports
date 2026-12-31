#!/bin/bash
F=/mnt/d/Projetos/ports/mightygunvolt-nx/build/seg/main/main.text.bin
O=~/mgv/main.dis
[ -s $O ] || /usr/bin/aarch64-linux-gnu-objdump -D -b binary -m aarch64 --adjust-vma=0x8005000 $F > $O
grep -n -E "$1" $O | head -${2:-40}
