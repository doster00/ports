#!/bin/bash
# Ciclo: compila (WSL) -> envia binário -> roda -> importa shaders novos no catálogo e retraduz.
# Uso: cycle.sh <tag> <collect 0|1> <segundos> [inject]   (RUN_ENV/CAP_EVERY passam ao run.sh)
set -u
E=/d/Projetos/ports/ninjagaiden; S=$E/src/ng-nx
MSYS_NO_PATHCONV=1 wsl bash -lc "cd /mnt/d/Projetos/ports/ninjagaiden/src/ng-nx && python3 -I build-local.py 2>&1 | grep -E '^ok|error:|catalogo'" || exit 1
bash $E/scripts/deploy.sh bin
bash $E/scripts/run.sh "$@"
R=$E/runs/$1
n=$(ls $R/nvn-zero-shader-*.bin 2>/dev/null | wc -l)
if [ "$n" -gt 0 ]; then
  cp -n $R/nvn-zero-shader-*.bin $S/shader-catalog/collected/
  (cd $S/shader-catalog && python -I build_catalog.py | grep -iE "entradas|total" | tail -2)
  (cd $S/shader-translator && python -I translator.py | tail -2 && python -I gen_catalog.py | tail -3)
fi
# capturas -> png
for f in $R/*.bin.gz; do [ -f "$f" ] && gunzip -f "$f"; done
python -I - "$R" <<'PY'
import sys,glob,os,zlib,struct
for f in sorted(glob.glob(sys.argv[1]+"/nvn-frame-ppm-*.bin")):
    d=open(f,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); px=parts[3][:w*h*3]
    raw=b''.join(b'\0'+px[y*w*3:(y+1)*w*3] for y in range(h))
    def ch(t,b): return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
    open(f[:-4]+'.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
    nz=sum(1 for i in range(0,len(px),3*97) if px[i]|px[i+1]|px[i+2])
    print(os.path.basename(f), w,"x",h, "nao-pretas:", nz, "de", len(px)//(3*97))
PY
grep -E "^STOP|NG_AUDREN|PORT_EXIT|RSS_PEAK" $R/test-$1.log | head -8
