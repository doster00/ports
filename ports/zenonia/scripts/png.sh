#!/bin/bash
# png.sh <pasta>: converte capturas .bin(.gz) em .png e mostra assinatura (crc, brilho)
R=$1; for f in $R/*.bin.gz; do [ -f "$f" ] && gunzip -f "$f"; done
python -I - "$R" <<'PY'
import sys,glob,os,zlib,struct
for f in sorted(glob.glob(sys.argv[1]+"/nvn-frame-ppm-*.bin"),key=lambda x:int(x.split('-')[-1][:-4])):
    d=open(f,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); px=parts[3][:w*h*3]
    if not os.path.exists(f[:-4]+'.png'):
        raw=b''.join(b'\0'+px[y*w*3:(y+1)*w*3] for y in range(h))
        def ch(t,b): return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
        open(f[:-4]+'.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
    print(f.split('-')[-1][:-4], zlib.crc32(px[::7])&0xffff, sum(px[::997])//max(1,len(px[::997])))
PY
