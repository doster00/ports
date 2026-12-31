#!/bin/bash
# Extrai o assembly NV dos controles despejados para build/shbin/<n>.asm (dados derivados do jogo: não distribuir).
O=/mnt/d/Projetos/ports/mightygunvolt-nx/build/shbin; mkdir -p $O; cd ~/mgv/run-data
for f in nvn-mgv-control-*; do n=${f##*-}; n=${n%.bin}; cp $f $O/$n.ctl; cp nvn-mgv-code-${f#nvn-mgv-control-} $O/$n.code
python3 -I - $f > $O/$n.asm <<'PY'
import sys,re
d=open(sys.argv[1],'rb').read()
m=re.search(rb'!!NV[\x09\x0a\x0d\x20-\x7e]+',d); print(m.group().decode())
PY
done; ls $O
