#!/bin/bash
# psy-stacks.sh SAIDA N: N amostras de pilha de todas as threads do jogo (gdb anexa e desanexa a cada uma).
O=$1; N=${2:-12}; p=$(pgrep -x psychonauts.aar) || exit 0
g=$(for t in /proc/$p/task/*; do echo "$(cut -d' ' -f14,15 $t/stat | awk '{print $1+$2}') $(basename $t)"; done | sort -n | tail -1 | cut -d' ' -f2)
echo "pid $p game-tid $g" >> $O
for i in $(seq $N); do
  echo "=== amostra $i $(date +%T) estado $(awk '/State/{print $2}' /proc/$p/task/$g/status) wchan $(cat /proc/$p/task/$g/wchan)" >> $O
  timeout 30 gdb -q -batch -p $p -ex "set pagination off" -ex "thread apply all bt 12" 2>/dev/null | grep -E "^Thread|^#" >> $O
  sleep 1
done
