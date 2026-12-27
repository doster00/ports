#!/bin/bash
# Do Git Bash: teste pela abertura do menu do ES + controle físico injetado. Uso: LF_HOST=ark@IP teste-es.sh <tag> <seg> "<agenda>" [cap]
H=${LF_HOST:?}; T=$1; S=$2; K=$3; C=${4:-5}; P=/roms/ports/lonefungus; cd "$(dirname "$0")/.."; O=captures/$T; mkdir -p $O; rm -f $O/*
scp -q dist/test/es-launch-test.sh dist/test/inject.py $H:$P/; scp -q dist/LoneFungus.sh $H:/roms/ports/LoneFungus.sh
ssh $H "pgrep -x lonefungus-nx && { echo ocupado; exit 1; }; grep -q XX_CAPTURE $P/port.env || echo 'export XX_CAPTURE=1' >> $P/port.env; sudo systemd-run --quiet --unit=lftest --uid=ark --gid=ark --collect -p RuntimeMaxSec=$((S+60)) -p 'ExecStopPost=+/bin/systemctl start emulationstation' -E HOME=/home/ark bash $P/es-launch-test.sh $S '$K' $C" || exit 1
sleep $((S+12)); for i in $(seq 40); do ssh $H "systemctl is-active --quiet lftest" || break; sleep 2; done
ssh $H "sed -i '/XX_CAPTURE/d' $P/port.env; cd $P/reports && tar czf - . ; systemctl is-active emulationstation >&2" | tar xzf - -C $O
python - $O <<'Y'
import sys,glob,os
from PIL import Image,ImageDraw
f=sorted(glob.glob(sys.argv[1]+'/cap-*.ppm'))[-24:]
W,H,c=480,270,4; m=Image.new('RGB',(W*c,(H+4)*((len(f)+c-1)//c or 1)))
for i,x in enumerate(f):
    im=Image.open(x).resize((W,H)); ImageDraw.Draw(im).text((200,2),os.path.basename(x)[4:7]+'s',fill='red'); m.paste(im,(W*(i%c),(H+4)*(i//c)))
m.save(sys.argv[1]+'/montagem.png')
Y
cat $O/info.txt; grep -a "STOP status\|PORT_EXIT" $O/log.txt
