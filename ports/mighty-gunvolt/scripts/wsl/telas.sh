#!/bin/bash
# telas.sh [segundos]: título em 640x480, 720x720, 1024x768, 1280x720 e 720x1280 (retrato, gira 90) no qemu; capturas em captures/telas.
S=${1:-110}; D=/mnt/d/Projetos/ports/mightygunvolt-nx/captures/telas; mkdir -p $D
for t in 640x480 720x720 1024x768 1280x720 720x1280; do
  W=${t%x*}; H=${t#*x}
  EW_SCREEN=$t bash /mnt/d/Projetos/ports/mightygunvolt-nx/scripts/wsl/ql.sh tela-$t $S AGG_DISPLAY_W=$W AGG_DISPLAY_H=$H >/dev/null 2>&1
  L=~/mgv/runs/tela-$t/log.txt; last=$(ls ~/mgv/runs/tela-$t/shots/*.png | sort | tail -2 | head -1)
  cp $last $D/$t.png
  echo "$t: $(grep -a -m1 '^NX-VIDEO/1' $L | grep -o 'effective=[a-z]* src=[0-9x]* drawable=[0-9x]* content=[0-9,]*') $(grep -a -m1 '^EW_ROTATE' $L) $(grep -a -c '^STOP' $L) paradas, captura $(basename $last)"
done
