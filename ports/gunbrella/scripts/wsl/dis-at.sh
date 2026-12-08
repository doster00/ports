#!/bin/bash
# Desmonta janela de um segmento .seg (dados do jogo). Uso: dis-at.sh <módulo> <offset hex> [antes] [depois]
cd /mnt/d/Projetos/ports/crypt-custodian/build/guest
m=$1; off=$(( $2 )); b=${3:-0x40}; a=${4:-0x40}
start=$(( off - b )); stop=$(( off + a ))
aarch64-linux-gnu-objdump -D -b binary -m aarch64 --start-address=$start --stop-address=$stop $m.text.seg | sed -n '8,$p'
