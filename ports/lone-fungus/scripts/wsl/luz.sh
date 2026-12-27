#!/bin/bash
# Segunda repetição da fase: a luz sai no mesmo lugar? (135 s: a fase só aparece por volta de 110 s no qemu, com 2 instâncias.)
cd /mnt/d/Projetos/ports/lonefungus/scripts/wsl
export LF_STEP=4 LF_TAIL=1 LF_SCREEN=640x360 LF_GEO=320x180
IN=$(python3 -c "print(','.join([f'{t}-{t+0.6}:{m}' for t,m in zip(range(16,56,3),['1','400']*20)]))")
C="XX_RENDER_W=640 XX_RENDER_H=360 LP_NUM_THREADS=3 XX_PROF=1 XX_CAPTURE=1 LF_INPUT=$IN LF_FF=99999 LF_FF_S=88"
rm -f ~/lf/data/capture.ppm ~/lf/data/capture.request; (sleep 122; touch ~/lf/data/capture.request) &
bash par.sh ${1:-135} "nativo2 $C" "emu2bloom AGG_CLIP_CONTROL=0 LF_BLOOM_STEP=3 $C" 2>&1 | grep -E "####|SAIDA"
S=~/AppData/Local/Temp/claude/s/291978275149/scratchpad; cd ~/lf
for t in nativo2 emu2bloom; do grep -aE "XX_CAPTURE|STOP|LF_BLOOM" run-$t/log.txt | sort | uniq -c; grep -a XX_PROF run-$t/log.txt | tail -1 | grep -o "top_prog.*"; done
ls -la data/capture.ppm && convert data/capture.ppm /tmp/cap.png || convert -size 640x360 xc:red /tmp/cap.png
claro() { for f in $(ls run-$1/shots/*.png); do [ $(stat -c %s $f) -gt 50000 ] && echo $f; done | tail -${2:-3}; }
montage $(claro g31fase 1) $(claro clipfase 1) /tmp/cap.png $(claro nativo2) $(claro emu2bloom) -tile 3x -geometry 600x338+3+3 $S/luz.png
