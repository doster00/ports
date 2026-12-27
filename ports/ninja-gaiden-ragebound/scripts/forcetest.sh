#!/bin/bash
# Uso: forcetest.sh <tag> <mode|none> <hashes,csv> [segundos] ; volume sempre 0
set -e
TAG=$1; MODE=$2; HS=$3; SECS=${4:-60}
B=/d/Projetos/ports/pipistrello/muse-handoff/pipistrello/build
IP=IP-DO-CONSOLE
cd $B/shader-translator
if [ "$MODE" = none ]; then env -u BC_FORCE_MODE python -I gen_catalog.py >/dev/null; else BC_FORCE_MODE=$MODE BC_FORCE_HASHES=$HS python -I gen_catalog.py >/dev/null; fi
wsl.exe -d Ubuntu-26.04 bash -lc "cd /mnt/d/Projetos/ports/pipistrello/muse-handoff/pipistrello/build && python3 -I build-local.py 2>&1 | grep -E '^ok|error:'"
scp -q $B/bin/pipistrello-nx ark@$IP:/roms/ports/pipistrello/bin/pipistrello-nx
RID=$((4000 + RANDOM % 5000))
ssh -n ark@$IP "amixer -q sset Master 0%; cd /roms/ports/pipistrello; export BC_DIAG=${BC_DIAG:-1} BC_SHADER_DUMP=${DUMP:-${BC_DIAG:-1}} T2_MEMORY_FLOOR_MIB=${FLOOR:-48}; rm -f data/nvn-frame-ppm-*; { [ -n \"$INJECT\" ] && (sleep 3; sudo -n python3 inject.py \"$INJECT\" > reports/inject-$TAG.log 2>&1 &) ; true; }; BC_CAPTURE_FIRST=1 BC_CAPTURE_EVERY=${CAP_EVERY:-150} timeout $((SECS+60)) bash run-test.sh $TAG $RID ${COLLECT:-0} $SECS >/dev/null 2>&1; amixer -q sset Master 0%; grep -E 'BC_CAPTURE_FIRST frame|PORT_EXIT|RSS_PEAK|ES=' reports/test-$TAG.log | tail -8; grep -E '^STOP|stop\(' reports/test-$TAG.log | head -3"
D=/d/Projetos/ports/pipistrello/captures/$TAG; mkdir -p $D
scp -q "ark@$IP:/roms/ports/pipistrello/data/nvn-frame-ppm-$RID-*.bin.gz" $D/ || true
cd $D; for f in *.gz; do [ -f "$f" ] && gunzip -f "$f"; done
python -I - "$D" <<'PY'
import sys,glob,os,zlib,struct
for f in sorted(glob.glob(sys.argv[1]+"/*.bin")):
    d=open(f,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); px=parts[3][:w*h*3]
    raw=b''.join(b'\0'+px[y*w*3:(y+1)*w*3] for y in range(h))
    def ch(t,b): return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
    open(f[:-4]+'.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
    nz=sum(1 for i in range(0,len(px),3*97) if px[i]|px[i+1]|px[i+2])
    print(os.path.basename(f), "amostras nao-pretas:", nz, "de", len(px)//(3*97))
PY
