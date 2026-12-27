from evd import *
import sys
def ob(oi): return names.get(oi,oi)
names={}
for i,f,p,n in chunks(M,B+0x10,E):
    if i in(0x2229,): 
        pass
def exprs(b,o):
    s=[]
    while o+4<=len(b):
        t,n=struct.unpack_from('<hh',b,o)
        if t==0 and n==0: break
        sz=struct.unpack_from('<H',b,o+4)[0]
        if t==0: s.append({2:'+',4:'-',6:'*',8:'/',10:'%'}.get(n,f'op{n}'))
        elif t==-1 and n==0: s.append(str(struct.unpack_from('<i',b,o+6)[0]))
        elif t==-1 and n==23: s.append('%g'%struct.unpack_from('<d',b,o+6)[0])
        elif t==-1 and n==-1: s.append('(')
        elif t==-1 and n==-2: s.append(')')
        elif t==-1 and n==-3: s.append(',')
        elif t>=2 or t==-7: s.append(f'[obj{t}.{n} #{struct.unpack_from("<H",b,o+6)[0]}'+(f' v{struct.unpack_from("<h",b,o+10)[0]}' if sz>=12 else '')+']')
        else: s.append(f'<{t}.{n}{" "+b[o+6:o+sz].hex() if sz>6 else ""}>')
        o+=max(sz,4) if t or sz else 4
        if t==0 : pass
    return ' '.join(s)
def params(b,o,np):
    r=[]
    for _ in range(np):
        sz,c=struct.unpack_from('<hh',b,o); d=b[o+4:o+sz]
        if c in(22,23,27,28,45,46,15,53,59,62): r.append((f'cmp{struct.unpack_from("<h",d,0)[0]} ' if 1 else '')+exprs(d,2))
        elif c==50: r.append(f'v{struct.unpack_from("<h",d,0)[0]}')
        else: r.append(f'p{c}:{d.hex()}')
        o+=sz
    return ' ; '.join(r)
def show(G,ids):
    for g,C,A in G:
        if g not in ids: continue
        print('G',g)
        for a in C: t,n,oi=struct.unpack_from('<hhH',a,2); print('   se',(t,n),'#%d'%oi,'NOT' if a[11]&1 else '',params(a,16,a[12]))
        for a in A: t,n,oi=struct.unpack_from('<hhH',a,2); print('   =>',(t,n),'#%d'%oi,params(a,14,a[12]))
if __name__=='__main__':
    G=dec(int(sys.argv[1])); ids=set()
    for x in sys.argv[2:]:
        a,_,b=x.partition('-'); ids|=set(range(int(a),int(b or a)+1))
    show(G,ids)
