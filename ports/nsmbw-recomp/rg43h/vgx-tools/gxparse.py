import struct, sys, collections
d=open(sys.argv[1],'rb').read()
cp={}; i=0; n=len(d)
ops=collections.Counter(); bp=collections.Counter(); bad=[]; draws=0; dverts=0; dl=0
CS=[1,1,2,2,4,0,0,0]
def vsize(fmt):
    lo=cp.get(0x50,0); hi=cp.get(0x60,0); a=cp.get(0x70+fmt,0); b=cp.get(0x80+fmt,0); c=cp.get(0x90+fmt,0)
    s=0
    s+= (lo&1)
    for k in range(8): s+= (lo>>(1+k))&1
    def att(t, direct):
        return 0 if t==0 else (direct if t==1 else (1 if t==2 else 2))
    pt=(lo>>9)&3; pcnt=a&1; pf=(a>>1)&7
    s+=att(pt,(3 if pcnt else 2)*CS[pf])
    nt=(lo>>11)&3; ncnt=(a>>9)&1; nf=(a>>10)&7; n3=(a>>31)&1
    if nt:
        if nt==1: s+=(9 if ncnt else 3)*CS[nf]
        else: s+=(3 if (ncnt and n3) else 1)*(1 if nt==2 else 2)
    csz=[2,3,4,2,3,4,4,4]
    for k,(sh,fs) in enumerate([(13,14),(15,18)]):
        t=(lo>>sh)&3; f=(a>>fs)&7
        s+=att(t,csz[f])
    tcnt=[(a>>21)&1,b&1,(b>>9)&1,(b>>18)&1,(b>>27)&1,(c>>5)&1,(c>>14)&1,(c>>23)&1]
    tf=[(a>>22)&7,(b>>1)&7,(b>>10)&7,(b>>19)&7,(b>>28)&7,(c>>6)&7,(c>>15)&7,(c>>24)&7]
    for k in range(8):
        t=(hi>>(2*k))&3
        s+=att(t,(2 if tcnt[k] else 1)*CS[tf[k]])
    return s
while i<n:
    op=d[i]
    if op==0x00: ops['nop']+=1; i+=1
    elif op==0x08:
        if i+6>n: break
        r=d[i+1]; v=struct.unpack('>I',d[i+2:i+6])[0]; cp[r]=v; ops['cp']+=1; i+=6
    elif op==0x10:
        if i+5>n: break
        h=struct.unpack('>I',d[i+1:i+5])[0]; cnt=((h>>16)&0xF)+1; ops['xf']+=1; i+=5+4*cnt
    elif op in (0x20,0x28,0x30,0x38): ops['xfidx']+=1; i+=5
    elif op==0x40: ops['calldl']+=1; dl+=1; i+=9
    elif op==0x48: ops['invvc']+=1; i+=1
    elif op==0x61:
        if i+5>n: break
        v=struct.unpack('>I',d[i+1:i+5])[0]; bp[v>>24]+=1; ops['bp']+=1; i+=5
    elif op&0x80:
        fmt=op&7; cntv=struct.unpack('>H',d[i+1:i+3])[0]; vs=vsize(fmt)
        draws+=1; dverts+=cntv; ops['draw']+=1; i+=3+cntv*vs
    else:
        bad.append((i,op)); i+=1
        if len(bad)>40: break
print('bytes',n,'parado em',i); print('ops',dict(ops)); print('draws',draws,'verts',dverts)
print('bp tex image3 (94-97,b4-b7):',sum(bp[r] for r in list(range(0x94,0x98))+list(range(0xB4,0xB8))),' image0 (88-8b,a8-ab):',sum(bp[r] for r in list(range(0x88,0x8C))+list(range(0xA8,0xAC))))
print('bp mais escritos:',[(hex(r),c) for r,c in bp.most_common(25)])
print('ruins (pos,op):',[(p,hex(o)) for p,o in bad[:20]])
if bad:
    p=bad[0][0]; print('contexto:',d[max(0,p-40):p+40].hex())
