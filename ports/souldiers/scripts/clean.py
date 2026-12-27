#!/usr/bin/env python3
"""clean.py <tag>...: resumo dos quadros SEM as capturas do roteiro (24/12/2026). A captura (shot) trava 200-600 ms e cai logo apos 'mark parado'
e ~3 s antes de 'mark fim'; aqui: parado+6 s ate fim-4,5 s."""
import sys, re, statistics as st
for t in sys.argv[1:]:
    d='D:/Projetos/ports/souldiers/captures/so-%s/'%t
    m={x[0]:float(x[1]) for x in re.findall(r'MARCA (\w+) frames ([\d.]+)',open(d+'inject.log').read())}
    shots=[l for l in open(d+'inject.log') if ' shot' in l]
    F=[l.split() for l in open(d+'frames.txt',errors='replace')]
    q=[(float(f[1]),float(f[2])) for f in F if len(f)==4 and m['parado']+6<=float(f[1])<m['fim']-4.5]
    v=[x[1] for x in q]; dv=[abs(a-b) for a,b in zip(v,v[1:])]
    T=sum(v)/1000
    print(f"{t:3} {len(v)/T:5.1f} fps | var med {st.median(dv):5.1f} | por minuto: >80 {sum(x>80 for x in v)*60/T:5.1f}  >100 {sum(x>100 for x in v)*60/T:5.1f}  >150 {sum(x>150 for x in v)*60/T:4.1f} | pior {max(v):4.0f} | travadas>100:",[(round(a-m['joga'],1),int(b)) for a,b in q if b>100])
