#!/bin/bash
# monta a maior captura de cada variante, com o nome. Uso: ori.sh saida.png tag...
o=$1; shift; f=""
for t in "$@"; do i=$(ls -S ~/lf/run-$t/shots/*.png | head -1); convert "$i" -gravity north -background white -splice 0x16 -pointsize 14 -annotate 0 "$t" /tmp/o-$t.png; f="$f /tmp/o-$t.png"; done
montage $f -tile 3x -geometry +3+3 "$o"
