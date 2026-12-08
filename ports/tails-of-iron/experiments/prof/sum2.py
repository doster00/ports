import sys, bisect, collections
syms=[]
for l in open('unity.nm',encoding='utf-8',errors='replace'):
    p=l.rstrip('\n').split(' ',2)
    if len(p)==3 and p[1] in 'tTwW' and p[0].strip(): syms.append((int(p[0],16)&~1,p[2][:110]))
syms.sort(); ss=[s[0] for s in syms]
base=None;stacks={};cnt=collections.Counter()
for l in open('prof-1.txt'):
    p=l.split()
    if not p: continue
    if p[0]=='module' and p[4]=='libunity.so' and base is None: base=int(p[1],16); end=int(p[2],16)
    elif p[0]=='stack': stacks[int(p[1])]=p
    elif p[0]=='seq' and p[1]==sys.argv[1]:
        for x in p[2:]: cnt[int(x.split(':')[1])]+=1
def un(a):
    if not(base<=a<end): return None
    o=a-base; i=bisect.bisect_right(ss,o)-1; return syms[i][1] if i>=0 else '?'
tot=sum(cnt.values()); selfc=collections.Counter(); ons=collections.Counter()
for sid,c in cnt.items():
    p=stacks[sid]; addrs=[int(p[6],16)]+[int(x.lstrip('~'),16) for x in p[9:]]
    n0=un(addrs[0]); 
    if n0: selfc[n0]+=c
    for n in set(filter(None,(un(a) for a in addrs))): ons[n]+=c
print('== libunity self'); [print('%5.1f%% %s'%(100*v/tot,k)) for k,v in selfc.most_common(20)]
print('== libunity na pilha'); [print('%5.1f%% %s'%(100*v/tot,k)) for k,v in ons.most_common(60)]
