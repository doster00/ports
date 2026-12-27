#!/bin/bash
# Do Git Bash: dispara o teste no R36S (destacado do SSH, com limite próprio), espera e traz tudo para captures/<tag>/.
# Uso: LF_HOST=ark@IP bash scripts/teste-r36s.sh <tag> <segundos> [VAR=v ...]
H=${LF_HOST:?defina LF_HOST}; T=$1; S=$2; shift 2; P=/roms/ports/lonefungus; cd "$(dirname "$0")/.."; O=captures/$T; mkdir -p $O; rm -f $O/*
E=""; for v in "$@"; do E="$E -E '$v'"; done
scp -q dist/test/run-r36s.sh $H:$P/run-r36s.new; scp -q dist/test/memrapido.py $H:$P/
ssh $H "pgrep -x lonefungus-nx && { echo ocupado; exit 1; }; mv $P/run-r36s.new $P/run-r36s.sh; sudo systemd-run --quiet --unit=lftest --uid=ark --gid=ark --collect -p RuntimeMaxSec=$((S+60)) -p 'ExecStopPost=+/bin/systemctl start emulationstation' -E HOME=/home/ark $E bash $P/run-r36s.sh $S" || exit 1
sleep $((S+8)); for i in $(seq 40); do ssh $H "systemctl is-active --quiet lftest" || break; sleep 2; done
ssh $H "cd $P/reports && tar czf - . ; systemctl is-active emulationstation >&2" | tar xzf - -C $O
python - $O <<'Y'
import sys,glob,os
from PIL import Image,ImageDraw
f=sorted(glob.glob(sys.argv[1]+'/cap-*.ppm')); n=min(len(f),24); f=f[-n:]
if n:
    W,H,c=480,270,4; m=Image.new('RGB',(W*c,(H+4)*((n+c-1)//c)))
    for i,x in enumerate(f):
        im=Image.open(x).resize((W,H)); ImageDraw.Draw(im).text((200,2),os.path.basename(x)[4:7]+'s',fill='red'); m.paste(im,(W*(i%c),(H+4)*(i//c)))
    m.save(sys.argv[1]+'/montagem.png')
print(n,'capturas')
Y
cat $O/medidas.log; grep -aE "STOP|FAULT|variant=X|LF_SHADER_MISSING|AGG_PRESENT|AGG_CLIP|XX_CAPTURE_ERROR|XX_WINDOW|LF_DAT|PORT_EXIT" $O/log.txt | sort | uniq -c | head -30; tail -4 $O/log.txt | cut -c1-300
