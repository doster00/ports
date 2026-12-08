#!/bin/bash
# Navegação interativa pelo DM_CTL: r36s-tlk.sh <nome> [espera_s] [tecla ...]; aperta cada tecla (1,2 s entre elas), espera e captura ~/tl-test/s-<nome>.png
N=$1; W=${2:-3}; shift 2; C=~/tl-test/control; F=~/tl-test/s-$N.png; rm -f $F
for k in "$@"; do echo "$k~0.3" >> $C; sleep 1.2; done
sleep $W; echo "shot $F" >> $C
for i in $(seq 1 40); do [ -s $F ] && break; sleep 0.5; done; ls -la $F 2>&1 | awk '{print $5, $9}'
