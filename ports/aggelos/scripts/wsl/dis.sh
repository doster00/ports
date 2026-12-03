#!/bin/bash
# Desmonta um segmento .seg (dados do jogo, só leitura) com base no endereço de carga. Uso: dis.sh <seg> <base> [grep]
f=$1; base=$2
aarch64-linux-gnu-objdump -D -b binary -m aarch64 --adjust-vma=$base "$f" | sed -n '8,$p'
