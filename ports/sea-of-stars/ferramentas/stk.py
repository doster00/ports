mods={}
for l in open('/tmp/sos-maps.txt'):
    r,off,p=l.split(); a,b=[int(x,16) for x in r.split('-')]; n=p.split('/')[-1]
    if n=='unity6-gles3': continue
    m=mods.setdefault(n,[None,0])
    if int(off,16)==0 and (m[0] is None or a<m[0]): m[0]=a
    m[1]=max(m[1],b)
out=[]
for l in open('/tmp/sos-stk.txt'):
    if ':' not in l or not l.startswith('0x7'): continue
    addr=int(l.split(':')[0],16)
    for w in l.split(':',1)[1].split():
        v=int(w,16)
        for n,(base,end) in mods.items():
            if base and base<=v<end: out.append('%s+0x%x'%(n,v-base))
print('\n'.join(out[:45]))
