import sys, bisect, collections
mods=[];jit=[];stacks={};cnt=collections.Counter()
for l in open(sys.argv[1]):
    p=l.split()
    if not p: continue
    if p[0]=='module': mods.append((int(p[1],16),int(p[2],16),p[4]))
    elif p[0]=='jit': jit.append((int(p[1],16),int(p[2],16),p[3]))
    elif p[0]=='stack': stacks[int(p[1])]=p
    elif p[0]=='seq' and p[1]==sys.argv[2]:
        for x in p[2:]: cnt[int(x.split(':')[1])]+=1
jit.sort(); js=[j[0] for j in jit]
def name(a):
    i=bisect.bisect_right(js,a)-1
    if i>=0 and a<jit[i][0]+jit[i][1]: return jit[i][2]
    for b,e,n in mods:
        if b<=a<e: return n+'+%x'%(a-b)
    return '?%x'%a
tot=sum(cnt.values()); selfm=collections.Counter(); inner=collections.Counter(); onstack=collections.Counter(); st=collections.Counter()
for sid,c in cnt.items():
    p=stacks[sid]; st[p[4]]+=c
    addrs=[int(p[6],16)]+[int(x.lstrip('~'),16) for x in p[9:]]
    ns=[name(a) for a in addrs]
    selfm[ns[0].split('+')[0] if not ns[0].startswith('M:') else 'managed']+=c
    m=next((n for n in ns if n[:2] in('M:','W:')),None)
    inner[m or '(sem managed)']+=c
    for n in set(x for x in ns if x[:2] in ('M:','W:')): onstack[n]+=c
print('total',tot,'estado',dict(st))
for t,cn in (('self modulo',selfm),('managed mais interno',inner),('managed na pilha',onstack)):
    print('==',t)
    for k,v in cn.most_common(25): print('%5.1f%% %s'%(100*v/tot,k))
