import re,sys
L=open('runE.log',errors='replace').read().splitlines()
fr={}; cur=None
for l in L:
    m=re.search(r'traceseq: drawn frame (\d+)',l)
    if m: cur=int(m.group(1)); fr[cur]=[]; continue
    if cur is not None and l.startswith('[trace]'): fr[cur].append(l)
def blocks(v):
    out=[];b=None
    for x in v:
        if 'draw prim' in x or 'COPY' in x:
            if b: out.append(b)
            b=[x]
        elif b is not None: b.append(x)
    if b: out.append(b)
    return out
A=blocks(fr[int(sys.argv[1])]); B=blocks(fr[int(sys.argv[2])])
print(len(A),len(B))
norm=lambda s: '' if 'texmap' in s else re.sub(r'0x[0-9a-f]{6,}','PTR',s)
nd=0
for i,(a,b) in enumerate(zip(A,B)):
    if [norm(x) for x in a]!=[norm(x) for x in b]:
        nd+=1
        if nd<=int(sys.argv[3]):
            print('== bloco',i)
            for x,y in zip(a,b):
                if norm(x)!=norm(y): print(' A',x[:220]); print(' B',y[:220])
print('blocos diferentes',nd)
