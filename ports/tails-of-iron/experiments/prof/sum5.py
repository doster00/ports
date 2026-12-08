import sys, bisect, collections
exec(open('sum2.py').read().split("tot=sum")[0].replace("sys.argv[1]","'0'"))
jit=[];
for l in open('prof-1.txt'):
    p=l.split()
    if p and p[0]=='jit': jit.append((int(p[1],16),int(p[2],16),p[3]))
jit.sort(); js=[j[0] for j in jit]
def jn(a):
    i=bisect.bisect_right(js,a)-1
    return jit[i][2] if i>=0 and a<jit[i][0]+jit[i][1] else None
det=collections.defaultdict(collections.Counter)
tot=sum(cnt.values()); outer=collections.Counter(); area=collections.Counter()
AREAS=[('Director','animacao/director'),('Animat','animacao/director'),('Canvas','UI canvas'),('UI::','UI canvas'),('Physics','fisica2d'),('b2','fisica2d'),('Render','render'),('Cull','render'),('Camera','render'),('ScriptableRender','render'),('Gfx','render'),('WaitFor','espera'),('Semaphore','espera'),('CallUpdateMethod','scripts'),('BehaviourManager','scripts'),('Particle','particulas'),('Sprite','sprites'),('Transform','transform'),('GarbageCollect','gc'),('AwakeFromLoad','carga')]
for sid,c in cnt.items():
    p=stacks[sid]; addrs=[int(p[6],16)]+[int(x.lstrip('~'),16) for x in p[9:]]
    ms=[n for n in (jn(a) for a in addrs) if n]
    outer[ms[-1] if ms else '-']+=c
    us=[un(a) for a in addrs]; us=[u for u in us if u]
    a='outro'
    for u in reversed(us):  # mais externo primeiro abaixo do PlayerLoop
        hit=[v for k,v in AREAS if k in u]
        if hit and 'PlayerLoop' not in u and 'nativeRender' not in u and 'ScriptingInvocation' not in u:
            a=hit[0]; i=us.index(u); det[a][' < '.join(x[:60] for x in us[max(0,i-2):i+1])]+=c; break
    if ms and a=='outro': a='scripts'
    area[a]+=c

for a in ('render','animacao/director','transform','fisica2d'):
    print('==',a)
    for k,v in det[a].most_common(12): print('%5.1f%% %s'%(100*v/tot,k))
