#!/bin/bash
# roda varios experimentos seguidos (uma linha por experimento: "nome<TAB>EXTRA") e junta os resumos
# uso: setsid nohup bash batch.sh lista.txt &   -> resultados em /home/ark/exp-results.txt, telas em /home/ark/shots/
OUT=/home/ark/exp-results.txt
mkdir -p /home/ark/shots
while IFS=$'\t' read -r name extra; do
  [ -z "$name" ] && continue
  echo "=== $name :: $extra" >> $OUT
  EXTRA="$extra" bash /home/ark/exp.sh >> $OUT 2>&1
  last=$(ls /roms/ports/seaofstars/reports/tela-*.rgba 2>/dev/null | tail -1)
  [ -n "$last" ] && cp "$last" /home/ark/shots/$name.rgba
  cp /roms/ports/seaofstars/launch.log /home/ark/shots/$name.log
  cp /tmp/exp.out /home/ark/shots/$name.out 2>/dev/null
done < "$1"
echo "=== FIM" >> $OUT
