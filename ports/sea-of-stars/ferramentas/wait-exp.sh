#!/bin/bash
# espera ate haver N resultados (ou FIM), no maximo ~9,5 min; uso: N=3 bash wait-exp.sh
F=/home/ark/exp-results.txt
for i in $(seq 1 114); do
  n=$(grep -c '^fps' $F 2>/dev/null); grep -q '=== FIM' $F 2>/dev/null && break
  [ "${n:-0}" -ge "${N:-1}" ] && break
  sleep 5
done
cat $F
