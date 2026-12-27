#!/bin/bash
# Compara variantes em paralelo no qemu. Uso: par.sh <segundos> "tag VAR=v VAR=v" "tag2 ..."
Q=/mnt/d/Projetos/ports/lonefungus/scripts/wsl/qemu-test.sh; SEC=$1; shift; n=87
S=${LF_OUT:-$HOME/lf}
for v in "$@"; do set -- $v; t=$1; shift; (LF_TAG=$t LF_DISPLAY=$n LF_TAIL=${LF_TAIL:-8} bash $Q $SEC "$@" > ~/lf/out-$t.txt 2>&1; montage ~/lf/run-$t/shots/*.png -tile 3x -geometry ${LF_GEO:-420x236}+3+3 $S/$t.png) & n=$((n+1)); L="$L $t"; done; wait
for t in $L; do echo "##### $t"; cut -c1-230 ~/lf/out-$t.txt
awk '/^Rss:/{r+=$2}/^Anonymous:/{a+=$2}END{print "RSS",r/1024,"anon",a/1024}' ~/lf/run-$t/smaps.txt; done
