#!/usr/bin/env python3
"""Soma captures/<tag>/perf.txt (miniperf): por fase do quadro (filhos de main+0x148bc4), exclusivo e inclusivo. Funções do host pelo nm em build/nm.txt."""
import sys,re,collections,bisect,os
N=[]
if os.path.exists('build/nm.txt'):
    for l in open('build/nm.txt'):
        p=l.split()
        if len(p)>=3 and p[1] in'tT': N.append((int(p[0],16),p[2]))
N.sort(); K=[a for a,_ in N]
BASE=0x1010000 if False else int(os.environ.get('LF_BASE','0'),16)
def nome(f):
    m=re.match(r'lonefungus-nx\+0x([0-9a-f]+)',f)
    if m and N:
        a=int(m[1],16)+BASE; i=bisect.bisect_right(K,a)-1; return N[i][1] if i>=0 else f
    return f.replace('main.text.seg','main').replace('sdk.text.seg','sdk')
fase=collections.Counter(); exc=collections.Counter(); inc=collections.Counter(); T=0; ker=0
for l in open(f'captures/{sys.argv[1]}/perf.txt'):
    if not l.startswith('C '): continue
    _,n,st=l.rstrip().split(' ',2); n=int(n); s=st.split(';'); T+=n
    try: i=s.index('main.text.seg+0x148bc4'); f=nome(s[i-1]); f+=' > '+nome(s[i-2]) if i>1 and f in('main+0xd6268',) else ''
    except ValueError: f='fora'
    fase[f]+=n; exc[nome(s[0])]+=n
    for x in {nome(q) for q in s}: inc[x]+=n
p=lambda t,c,k:print('==',t,*(f'\n {100*v/T:5.1f}% {a}' for a,v in c.most_common(k)))
print('amostras',T); p('fase',fase,14); p('exclusivo',exc,32); p('inclusivo',inc,60)
# dentro do laço de eventos: quem ele chama (função da tabela) e, para sinais, de onde vêm
d=collections.Counter(); sg=collections.Counter(); act=collections.Counter()
for l in open(f'captures/{sys.argv[1]}/perf.txt'):
    if not l.startswith('C '): continue
    _,n,st=l.rstrip().split(' ',2); n=int(n); s=[nome(q) for q in st.split(';')]
    if any('vdso' in x for x in s): i=[k for k,x in enumerate(s) if 'vdso' in x][0]; sg[s[i+1] if i+1<len(s) else '?']+=n
    if 'lf_ev_list' in s:
        i=s.index('lf_ev_list'); d[s[i-1] if i else '(proprio)']+=n
        if 'main+0xda240' in s[:i]: k=s.index('main+0xda240'); act[s[k-1] if k else '-']+=n
p('chamado pelo laco',d,40); p('sinais em',sg,14); p('acoes',act,14)
