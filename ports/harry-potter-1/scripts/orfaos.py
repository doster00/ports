#!/usr/bin/env python3
"""Inicios de funcao (alinhados em 16 depois de int3/nop, ou logo apos ret+enchimento) que o tradutor nao conhece e que alguem cita
(ponteiro em dados ou imediato de 4 bytes no codigo). -a: soma a config/missed.txt."""
import importlib.util,os,re,struct,sys
G=os.path.expanduser('~/hp1/'); H=os.path.dirname(os.path.abspath(__file__))
sp=importlib.util.spec_from_file_location('xd',H+'/dis.py'); m=importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
have={int(x,16) for x in re.findall(r'\{0x([0-9A-F]+)u, sub_',open(G+'generated/game/x86_func_mapping.cpp').read())}
u=m.u; hs=u(0x120)-m.base; T=None; refs={}
for i in range(u(0x11C)):
    o=hs+i*56; n=u(o+20)-m.base; nome=m.d[n:m.d.index(b'\0',n)].decode('latin1')
    if nome=='.text': T=m.SEC[i]
v,vs,r,rs,f=T; b=m.d[r:r+rs]; cand=set()
for k in range(16,rs,16):
    if b[k-1] in(0xCC,0x90) and b[k] not in(0xCC,0x90,0) and v+k not in have: cand.add(v+k)
print(len(cand),'inicios alinhados desconhecidos')
for vv,vvs,rr,rrs,ff in m.SEC:
    bb=m.d[rr:rr+rrs]
    for off in range(4):
        for k,(x,) in enumerate(struct.iter_unpack('<I',bb[off:off+(len(bb)-off)//4*4])):
            if x in cand: refs.setdefault(x,[]).append(vv+off+k*4)
# chamada/salto relativo
for vv,vvs,rr,rrs,ff in m.SEC:
    if not ff&4: continue
    bb=m.d[rr:rr+rrs]
    for mm in re.finditer(rb'[\xe8\xe9]',bb):
        p=mm.start()
        if p+5<=len(bb):
            x=(vv+p+5+struct.unpack_from('<i',bb,p+1)[0])&0xffffffff
            if x in cand: refs.setdefault(x,[]).append(vv+p)
RUIM={'adc','sbb','loopne','loope','loop','enter','insb','insd','outsb','outsd','in','out','xchg','aaa','aas','daa','das','arpl','bound','les','lds','salc','into','hlt','cli','sti','ljmp','lcall','sldt','jns','jne','je','jnp','jp','ret'}
def bom(x):
    I=list(m.md.disasm(m.at(x,24),x))[:3]
    return len(I)==3 and not any(i.mnemonic in RUIM for i in I[:2]) and I[0].bytes[:2]!=b'\0\0' and 'cs:' not in I[0].op_str and not (I[0].mnemonic=='or' and '[eax], ch' in I[0].op_str)
def imediato(y):  # push imm32, mov reg,imm32, mov [mem],imm32, ou a propria chamada relativa
    q=m.at(y-8,8); return len(q)==8 and (q[7]==0x68 or 0xB8<=q[7]<=0xBF or 0xC7 in q[1:7] or m.at(y,1) in(b'\xe8',b'\xe9')) or not any(a<=y<a+c and ff&4 and a<0x1fa4e0 for a,_v,_r,c,ff in m.SEC)
refs={x:R for x,R in refs.items() if bom(x) and any(imediato(y) for y in R)}
for x in sorted(refs): print('%X <- %s'%(x,' '.join('%X'%y for y in refs[x][:4])),' '.join(i.mnemonic+' '+i.op_str for i in list(m.md.disasm(m.at(x,24),x))[:3]))
if '-a' in sys.argv:
    p=G+'config/missed.txt'; L=set(open(p).read().split('\n'))|{'153dd1 %x'%x for x in refs}; open(p,'w').write('\n'.join(sorted(l for l in L if l))+'\n')
    print(len(refs),'somados')
