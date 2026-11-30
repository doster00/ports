#!/bin/bash
# cmpmix.sh "bin:VAR=v VAR2=v" ... : cmpbin2 por spec + médias do [mixlog] na janela do título
for spec in "$@"; do
  bash /tmp/cmpbin2.sh "$spec"
  awk '/scene -> 0x005 STAGE/{s=1;next} s&&/scene ->/{exit} s&&/\[mixlog\]/{n++; if(n>1){m+=$5; w+=$11; c+=$15; k++}} END{if(k) printf "   mix %.1f ms/s, espera do jogo %.1f ms/s, callback %.1f ms/s (%d amostras)\n", m/k, w/k, c/k, k}' /tmp/vgxrun.log
  grep -c "underrun\|XRUN" /tmp/vgxrun.log
done
