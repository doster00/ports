#!/bin/bash
# ciclo.sh [voltas] [segundos]: traduz, compila (pc), roda; funcao que faltou entra em config/missed.txt e repete
S=/mnt/d/Projetos/ports/hp1-xbox/scripts; G=~/hp1; T=${2:-150}
for v in $(seq ${1:-5}); do
  echo "#### volta $v ($(date +%H:%M))"; bash $S/2-gerar.sh | grep "^functions\|not code\|saiu"
  bash $S/3-compilar.sh pc 2>&1 | grep -v "^user\|^sys\|epocas" || true
  rm -f $G/build-pc/missed.txt; bash $S/pc.sh $T HP_PAD=auto
  grep -c passos= $G/run.log; grep "error\|teste:\|sinal" $G/run.log | head -12
  [ -s $G/build-pc/missed.txt ] || break
  cat $G/build-pc/missed.txt >> $G/config/missed.txt; sort -u -o $G/config/missed.txt $G/config/missed.txt
done
grep passos= $G/run.log | awk 'NR%4==1' | tail -50
