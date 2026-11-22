#!/bin/bash
# espera o long.sh terminar (max ~9,5 min) e mostra o resultado
for i in $(seq 1 114); do
  ps -eo args | awk '/bash long.sh/ && !/awk/ {f=1} END {exit !f}' || break
  sleep 5
done
cat /home/ark/long-result.txt
