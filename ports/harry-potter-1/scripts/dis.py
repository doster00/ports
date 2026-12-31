#!/usr/bin/env python3
"""dis.py <endereco> [bytes]          desmonta;   dis.py -c <endereco> [antes] [max]   mostra quem chama (E8 direto)"""
import os,struct,sys
from capstone import *
d=open(os.path.expanduser('~/hp1/assets/default.xbe'),'rb').read(); u=lambda o:struct.unpack_from('<I',d,o)[0]
base=u(0x104); s=u(0x120)-base
SEC=[(u(s+i*56+4),u(s+i*56+8),u(s+i*56+12),u(s+i*56+16),u(s+i*56)) for i in range(u(0x11C))]
def at(va,n):
    for v,vs,r,rs,f in SEC:
        if v<=va<v+rs: return d[r+va-v:r+min(rs,va-v+n)]
    return b''
md=Cs(CS_ARCH_X86,CS_MODE_32)
def show(va,n,mark=None,stop=False):
    for i in md.disasm(at(va,n),va):
        print('%s%08X  %-22s %s %s'%('>>' if i.address==mark else '  ',i.address,i.bytes.hex(),i.mnemonic,i.op_str))
        if stop and i.mnemonic in('ret','int3'): break
if __name__=='__main__':
    a=sys.argv[1:]
    if a[0]=='-c':
        t=int(a[1],16); before=int(a[2]) if len(a)>2 else 40; mx=int(a[3]) if len(a)>3 else 4; hits=[]
        for v,vs,r,rs,f in SEC:
            if not f&4: continue
            b=d[r:r+rs]; p=b.find(b'\xe8')
            while p>=0:
                if p+5<=len(b) and (v+p+5+struct.unpack_from('<i',b,p+1)[0])&0xffffffff==t: hits.append(v+p)
                p=b.find(b'\xe8',p+1)
        print(len(hits),'chamadas:',' '.join('%X'%h for h in hits[:20]))
        for h in hits[:mx]:
            for off in range(before,before+16):          # alinha: a chamada precisa cair num inicio de instrucao
                if any(i.address==h for i in md.disasm(at(h-off,off+5),h-off)): break
            print('--'); show(h-off,off+5,h)
    else: show(int(a[0],16),int(a[1],0) if len(a)>1 else 0x400,None,len(a)<2)
