#!/bin/bash
# ab.sh SEG "VAR=.." "VAR=.." ...: uma rodada curta por conjunto; mostra quantos quadros amostrados tiveram pontos acesos.
S=$1; shift
for V in "$@"; do EXTRA="$V" timeout $((S+60)) bash ~/mgvteste.sh $S "" >/dev/null 2>&1
echo "[$V] com imagem: $(grep -a NVN_PRESENT_PIXELS ~/mgvx/log.txt | grep -vc 'nonblack=0 ') de $(grep -ac NVN_PRESENT_PIXELS ~/mgvx/log.txt)"; done
