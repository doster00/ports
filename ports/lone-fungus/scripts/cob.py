#!/usr/bin/env python3
"""Funções de um intervalo do main: blocos executados (build/cobertura.txt) e quem as chama. Uso: cob.py <ini> <fim>"""
import struct,bisect,collections,sys
from pathlib import Path
P=Path(__file__).resolve().parent.parent; T=(P/'build/guest/main.text.seg').read_bytes(); C={int(l,16) for l in open(P/'build/cobertura.txt')}
X=collections.defaultdict(set); chama=[]
for a in range(0,len(T),4):
    w=struct.unpack_from('<I',T,a)[0]
    if w>>26 in(0x25,5):
        t=w&0x3ffffff; t=a+(t-(1<<26) if t>>25 else t)*4
        if 0<=t<len(T): chama.append((a,t,w>>31))
D=(P/'build/guest/main.data.seg').read_bytes()
F={t for a,t,l in chama if l}|{v for v,in struct.iter_unpack('<Q',D[:len(D)//8*8]) if 0<v<0x198000 and v%4==0}; F=sorted(F)
fn=lambda a:F[bisect.bisect_right(F,a)-1]
for a,t,l in chama:
    if l or fn(a)!=t: X[t].add(fn(a))
n=collections.Counter(fn(c) for c in C if c>=F[0])
lo,hi=(int(x,16) for x in sys.argv[1:3])
for f in F:
    if lo<=f<hi: print(f'{f:x} blocos={n[f]} por', ' '.join(f'{x:x}:{n[x]}' for x in sorted(X[f]))[:150])
