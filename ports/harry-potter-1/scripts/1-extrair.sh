#!/bin/bash
# 1-extrair.sh "<arquivo.7z ou .iso do usuario, caminho /mnt/...>"  so leitura na origem. ISO temporaria no D: (o disco do WSL mora no C:).
set -e
A="$1"; B=~/hp2/xb; G=~/hp1; T=/mnt/d/Projetos/ports/hp1-xbox/gamedata; mkdir -p $G/assets $G/config $T
L=$(df --output=avail -BG /mnt/c | tail -1 | tr -dc 0-9); [ "$L" -ge 15 ] || { echo "so $L GB livres no C:, paro"; exit 1; }
if [ ! -f $G/assets/.ok ]; then
  I="$A"
  if [[ "$A" == *.7z ]]; then
    ls $T/*.iso >/dev/null 2>&1 || "/mnt/c/Program Files/7-Zip/7z.exe" x -y -bd -bso0 "-o$(wslpath -w $T)" "$(wslpath -w "$A")" "*.iso"
    I=$(ls $T/*.iso | head -1)
  fi
  python3 -I - "$B/san/mac" "$I" $G/assets <<'P'
import sys,os
sys.path.insert(0,sys.argv[1]); import xdvdfs
n=0; raiz=os.path.realpath(sys.argv[3])
with xdvdfs.open_disc(sys.argv[2]) as d:
    for e in d.walk():
        p=os.path.realpath(os.path.join(raiz,e.path)); assert p.startswith(raiz+'/'),e.path
        if e.is_dir: os.makedirs(p,exist_ok=True); continue
        os.makedirs(os.path.dirname(p),exist_ok=True)
        with open(p,'wb') as f:
            for c in d.iter_file(e.path): f.write(c)
        n+=1
print(n,'arquivos'); open(os.path.join(raiz,'.ok'),'w').close()
P
fi
du -sh $G/assets; ls -la $G/assets | head -40; find $G/assets -type f | sed 's/.*\.//' | tr A-Z a-z | sort | uniq -c | sort -rn | head -30; sha1sum $G/assets/default.xbe
python3 -I - $G/assets/default.xbe <<'P'
import struct,sys
d=open(sys.argv[1],'rb').read(); u=lambda o:struct.unpack_from('<I',d,o)[0]
base=u(0x104); cert=u(0x118)-base
print('tam',len(d),'base %X'%base,'entry(cru) %X'%u(0x128),'thunk(cru) %X'%u(0x158))
print('titulo %08X'%u(cert+8), d[cert+12:cert+92].decode('utf-16le').strip('\0'), 'regiao',u(cert+0xA0))
n,s=u(0x11C),u(0x120)-base
for i in range(n):
    o=s+i*56; nm=u(o+20)-base; print('secao %-12s va %06X vs %7d raw %6X rs %7d fl %X'%(d[nm:d.index(b'\0',nm)].decode('latin1'),u(o+4),u(o+8),u(o+12),u(o+16),u(o)))
n,s=u(0x160),u(0x164)-base
for i in range(n):
    o=s+i*16; print('lib',d[o:o+8].rstrip(b'\0').decode('latin1'),struct.unpack_from('<4H',d,o+8))
P
[ -f $G/config/game.toml ] || $B/tools-build/b/xbe_symbols $G/assets/default.xbe $B/xbrec/xdk --out $G/config/game.toml > $G/config/symbols.log 2>&1 || echo "xbe_symbols saiu com erro $?"
wc -l $G/config/*; tail -30 $G/config/symbols.log; grep -n '"?"\|= *0x0* *$\|not found\|missing' $G/config/game.toml | head -60
