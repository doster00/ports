#!/bin/bash
# dis.sh <inicio> <fim> : desmonta o main (imagem plana, base 0x8005000)
F=/mnt/d/Projetos/ports/mightygunvolt-nx/build/seg/main/main.text.bin
OD=/usr/bin/aarch64-linux-gnu-objdump
$OD -D -b binary -m aarch64 --adjust-vma=0x8005000 --start-address=$1 --stop-address=$2 $F 2>&1 | tail -n +7
