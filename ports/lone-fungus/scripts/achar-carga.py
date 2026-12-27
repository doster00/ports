#!/usr/bin/env python3
"""Lone Fungus: desmonta o main em volta de quem usa uma string ou chama uma função importada.
Uso (WSL, capstone): achar-carga.py str <texto> | call <import> | dis <ini> <fim>   (offsets do main)"""
import sys, struct
sys.path.insert(0,'/mnt/d/Projetos/claude/tools/switch'); import swpkg, capstone
i=swpkg.parse_nso('/mnt/d/Projetos/ports/lonefungus/gamedata/switch/ExeFS/main'); g=i['_segments']; T=g['text']
M={k:i['segments'][k]['mem_off'] for k in('text','ro','data')}
img=bytearray(M['data']+len(g['data']))
for k in M: img[M[k]:M[k]+len(g[k])]=g[k]
o,s=i['dynsym'];so,ss=i['dynstr'];ro=g['ro'];st=ro[so:so+ss]
def sym(n): a=struct.unpack_from('<I',ro,o+n*24)[0]; return st[a:st.index(b'\0',a)].decode()
# relocações: RELA/JMPREL pela dynamic
dyn={}; mod=struct.unpack_from('<I',img,4)[0]; d=mod+struct.unpack_from('<i',img,mod+4)[0]
while True:
    t,v=struct.unpack_from('<QQ',img,d); d+=16
    if not t: break
    dyn[t]=v
got={}
for a,n in((dyn.get(7),dyn.get(8,0)),(dyn.get(23),dyn.get(2,0))):
    if a:
        for k in range(n//24):
            of,inf,ad=struct.unpack_from('<QQq',img,a+k*24)
            if inf>>32: got[of]=sym(inf>>32)
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_ARM); 
def sx(v,b): return v-(1<<b) if v>>(b-1)&1 else v
W=struct.unpack('<%dI'%(len(T)//4),T[:len(T)//4*4]); plt={}
for n in range(len(W)-3):
    w=W[n]
    if (w&0x9f00001f)==0x90000010 and (W[n+1]&0xffc003ff)==0xf9400211:
        a=((n*4)&~4095)+(sx(((w>>5&0x7ffff)<<2)|(w>>29&3),21)<<12)+(W[n+1]>>10&0xfff)*8
        if a in got: plt[n*4]=got[a]
def cs(a):
    e=img.find(b'\0',a,a+60); b=bytes(img[a:e]) if e>a else b''
    return b.decode('latin1') if len(b)>2 and all(32<=c<127 for c in b) else ''
def dis(a,b):
    page={}
    for x in md.disasm(T[a:b],a):
        c=''
        if x.mnemonic=='adrp': r,v=x.op_str.split(', #'); page[r]=int(v,16)
        elif x.mnemonic in('bl','b') and '#' in x.op_str: c=plt.get(int(x.op_str.split('#')[1],16),'')
        elif x.mnemonic=='add' and x.op_str.count('#')==1:
            p=x.op_str.split(', '); 
            if p[1] in page and len(p)==3: c='"'+cs(page[p[1]]+int(p[2][1:],16))+'"'
        print(f'{x.address:#08x} {x.mnemonic:7}{x.op_str} {"; "+c if c and c!=chr(34)*2 else ""}')
if sys.argv[1]=='dis': dis(int(sys.argv[2],16),int(sys.argv[3],16))
else:
    hits=[]
    if sys.argv[1]=='call':
        t={a for a,n in plt.items() if n==sys.argv[2]}
        hits=[n*4 for n,w in enumerate(W) if w>>26 in(0x25,5) and n*4+(sx(w&0x3ffffff,26)<<2) in t]
    else:
        ta=bytes(img).find(sys.argv[2].encode()+b'\0'); 
        for n,w in enumerate(W[:-6]):
            if (w&0x9f000000)==0x90000000 and ((n*4)&~4095)+(sx(((w>>5&0x7ffff)<<2)|(w>>29&3),21)<<12)==ta&~4095:
                for k in range(1,6):
                    v=W[n+k]
                    if (v&0xffc00000)==0x91000000 and (v>>10&0xfff)==ta&4095 and (v>>5&31)==(w&31): hits.append((n+k)*4)
    print(sys.argv[1:],[hex(h) for h in hits])
