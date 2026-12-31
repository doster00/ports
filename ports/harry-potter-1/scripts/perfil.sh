#!/bin/bash
# perfil.sh <amostras> [linhas]: traduz HP_SAMPLE com o binario ARM64 com simbolos; soma por funcao (PC) e por quem chamou (LR)
B=~/hp1/build-a64/hp1; python3 - "$1" "$B" "${2:-45}" <<'P'
import sys,subprocess,bisect,collections
f,b,n=sys.argv[1],sys.argv[2],int(sys.argv[3])
nm=subprocess.run(['nm','-C','--defined-only',b],capture_output=True,text=True).stdout
t=sorted((int(l.split(' ',2)[0],16),l.split(' ',2)[2]) for l in nm.splitlines() if l.split(' ',2)[1] in 'tTwW'); k=[a for a,_ in t]
def nome(so,off):
    if so!='hp1': return so
    i=bisect.bisect_right(k,off)-1; return t[i][1][:70] if i>=0 else '?'
c=collections.Counter(); par=collections.Counter(); tot=0; st=[]
for l in open(f):
    w=l.split(); a,o,b2,p=w[:4]; tot+=1; st.append([nome('hp1',0) if 0 else w[4:],nome(a,int(o,16))]); x=nome(a,int(o,16)); c[x]+=1; par[(x,nome(b2,int(p,16)))]+=1
print(tot,'amostras (ms de CPU)')
for x,m in c.most_common(n):
    q=[(y[1],v) for y,v in par.most_common() if y[0]==x][:3]
    print(f'{100*m/tot:5.1f}% {x:60s} <- '+', '.join(f'{y[:32]} {100*v//m}%' for y,v in q))
# tempo inclusivo por funcao do jogo, pela pilha do convidado
g=sorted(int(m[4:12],16) for _,m in t if m.startswith('sub_') and len(m)==12); inc=collections.Counter()
for w,leaf in st:
    s=set()
    for v in w:
        i=bisect.bisect_right(g,int(v,16))-1; s.add('sub_%08X'%g[i])
    if leaf.startswith('sub_'): s.add(leaf)
    inc.update(s)
print('--- inclusivo')
print('  '.join(f'{x[4:]}={100*m/tot:.0f}%' for x,m in inc.most_common(130)))
P
