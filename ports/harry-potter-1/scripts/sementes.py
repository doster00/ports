#!/usr/bin/env python3
"""Ponteiros para codigo em .rdata/.data que o tradutor nao transformou em funcao -> config/missed.txt (soma aos ja vistos na execucao).
Aceita so os que estao em tabela (vizinho tambem aponta p/ codigo) e desmontam ate um fim plausivel. -n: so mostra."""
import importlib.util,os,re,struct,sys
from capstone import *
G=os.path.expanduser('~/hp1/'); H=os.path.dirname(os.path.abspath(__file__))
sp=importlib.util.spec_from_file_location('xd',H+'/dis.py'); m=importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
have={int(x,16) for x in re.findall(r'\{0x([0-9A-F]+)u, sub_',open(G+'generated/game/x86_func_mapping.cpp').read())}
u=m.u; hs=u(0x120)-m.base; secs=[]
for i in range(u(0x11C)):
    o=hs+i*56; n=u(o+20)-m.base; secs.append((m.d[n:m.d.index(b'\0',n)].decode('latin1'),)+m.SEC[i])
CODE=[(v,v+rs) for n,v,vs,r,rs,f in secs if not n.startswith(('.rdata','.data','DSK','XON_','DOLBY','$$','.XTL'))]
code=lambda a:any(x<=a<y for x,y in CODE)
BAD={'in','out','insb','insd','outsb','outsd','hlt','into','aaa','aas','daa','das','aam','aad','arpl','bound','les','lds','lss','lfs','lgs','salc','int1','iretd','retf','ljmp','lcall','cli','sti','enter','push es','fbld','fbstp','popal','pushal','cmc','icebp','sldt','lldt','str','verr','sysret'}
def fim(a):
    n=0
    for i in m.md.disasm(m.at(a,0x3000),a):
        n+=1
        if i.mnemonic in BAD or (i.mnemonic=='add' and i.bytes[:2]==b'\0\0'): return 0
        if i.mnemonic in('ret','jmp','int3'): return n
        if n>1500: return n
    return 0
ok={};rej=0;mot=[];nao=[]
for n,v,vs,r,rs,f in secs:
    if n not in('.rdata','.data'): continue
    P=[u(r+k) for k in range(0,rs-3,4)]
    for k,x in enumerate(P):
        if x in have or not code(x): continue
        viz=(k and code(P[k-1])) or (k+1<len(P) and code(P[k+1]))
        prev=m.at(x-1,1); borda=prev in(b'\xcc',b'\x90',b'\xc3',b'\0') or m.at(x-3,1)==b'\xc2' or m.at(x-5,1)==b'\xe9' or m.at(x-2,1)==b'\xeb'
        alinhada=x%16==0 and prev in(b'\xcc',b'\x90')   # inicio alinhado depois de enchimento: e funcao, mesmo sem vizinho ou fim claro
        if (viz and borda and fim(x)) or (alinhada and next(m.md.disasm(m.at(x,16),x),None)): ok[x]=v+k*4; mot.append((x,viz,fim(x)))
        else: rej+=1; nao.append((x,v+k*4,bool(viz),borda,fim(x)))
print(len(ok),'sementes novas;',rej,'recusadas'); 
for x in list(sorted(ok))[:12]: print('  %X em %X'%(x,ok[x]))
if '-n' in sys.argv:
    print('fracas:',['%X viz=%d fim=%d'%(x,bool(a),b) for x,a,b in mot if not(a and b)][:40]); print('recusadas perto de codigo:',['%X@%X v%d b%d f%d'%t for t in nao if (t[2] or t[3]) and t[4]][:150])
if '-n' not in sys.argv:
    p=G+'config/missed.txt'; L=set(open(p).read().split('\n')) if os.path.exists(p) else set()
    if os.path.exists(G+'build-pc/missed.txt'): L|=set(open(G+'build-pc/missed.txt').read().split('\n'))
    L|={'153dd1 %x'%x for x in ok}; L={l.strip() for l in L if l.strip()}
    open(p,'w').write('\n'.join(sorted(L))+'\n'); print(len(L),'linhas em missed.txt')
