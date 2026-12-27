#!/bin/bash
# Blocos do main executados até a tela de saves (qemu -d in_asm). Saída: build/cobertura.txt (offsets do main).
P=/mnt/d/Projetos/ports/lonefungus
QEMU_LOG=in_asm QEMU_LOG_FILENAME=$HOME/lf/asm.log QEMU_DFILTER=0x8005000+0x199310 LF_TAG=cob LF_STEP=4 LF_TAIL=3 bash $P/scripts/wsl/qemu-test.sh ${1:-60} LF_BATCH=0 LF_SKIP=0 LF_EV=${LF_EV:-0} "LF_INPUT=${IN:-20-20.5:1,24-24.5:1}" XX_RENDER_W=640 XX_RENDER_H=360 LF_FF=99999 LF_FF_S=${FFS:-26}
grep -oE '^0x0*8[0-9a-f]{6}:' ~/lf/asm.log | sort -u | python3 -c "import sys
for l in sys.stdin: print(hex(int(l.strip()[:-1],16)-0x8005000))" > $P/build/cobertura.txt; wc -l $P/build/cobertura.txt; ls ~/lf/run-cob/shots | tail -2
montage ~/lf/run-cob/shots/*.png -tile 5x -geometry 320x180+2+2 $P/captures/cob.png
