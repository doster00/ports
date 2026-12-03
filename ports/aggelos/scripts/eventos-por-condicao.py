import capstone,sys,bisect,collections
B=0x8004000
d=open('D:/Projetos/ports/aggelos/build/guest/main.text.seg','rb').read()
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_ARM); md.skipdata=True
starts=set()
prev=None
for i in md.disasm_lite(d,B):
    a,s,m,o=i
    if m=='bl' and o.startswith('#'): starts.add(int(o[1:],16))
    if m=='stp' and o.startswith('x29, x30, [sp, #-'): pass
    if prev in ('ret','b') and m in ('stp','sub','str','mov','paciasp'): starts.add(a)
    prev=m
S=sorted(starts)
def fn(x):
    i=bisect.bisect_right(S,x)-1; return S[i] if i>=0 else 0
def parse(p):
    st=[];cur=[]
    for l in open(p,errors='replace'):
        l=l.strip()
        if not l:
            if cur: st.append(cur); cur=[]
            continue
        p=l.split()
        try: a=int(p[0],16)
        except: continue
        cur.append((a,'main.text' in l))
    if cur: st.append(cur)
    return st
fps={'full':15.05,'short':19.98}
for name in ('full','short'):
    st=parse(f'D:/Projetos/ports/aggelos/captures/perfil-floresta-0312/{name}.stacks')
    k=1000/499/12/fps[name]
    tot=collections.Counter(); leaf=collections.Counter(); n=0
    for s in st:
        addrs=[a&~3 for a,_ in s]
        if 0x814fc64 not in addrs: continue
        n+=1
        j=addrs.index(0x814fc64)
        disp=addrs[j-1] if j>=1 else None
        if disp==0x8160ca8:
            cf=fn(addrs[j-2]) if j>=2 else -1
            key=('C',cf)
        elif disp==0x8160ccc:
            # action: inside 815e7f0, next frame = action routine
            af=fn(addrs[j-3]) if j>=3 else -1
            key=('A',af, addrs[j-2] if j>=2 else -1)
        else: key=('o',disp)
        tot[key]+=1
        leaf[(key[0],key[1],fn(addrs[0]))]+=1
    print(f'== {name}: {n} amostras eventos = {n*k:.1f} ms/quadro')
    for key,c in tot.most_common(25): print(f'  {key[0]} {" ".join(hex(x) if isinstance(x,int) and x>0 else str(x) for x in key[1:])}  {c*k:5.2f} ms')
    print('  -- por folha')
    for key,c in leaf.most_common(20): print(f'  {key[0]} {hex(key[1]) if key[1] and key[1]>0 else key[1]} folha {hex(key[2])} {c*k:5.2f} ms')

print('== totais por classe e grupos nomeados')
G={0x813b430:'valor alteravel cmp (0x813b450)',0x81385d8:'colide com (0x8138710)',0x8138c80:'colisao/sobreposicao (0x8138cbc)',0x8139e34:'cond 0x8139e00 (grupo, 0x813c360)',0x813bfe8:'cond 0x813c040 (grupo)',0x813c234:'cond 0x813c234',0x8138a34:'cond c/ vetor (0x8138a34, new)'}
for name in ('full','short'):
    st=parse(f'D:/Projetos/ports/aggelos/captures/perfil-floresta-0312/{name}.stacks'); k=1000/499/12/fps[name]
    cl=collections.Counter()
    for s in st:
        a=[x&~3 for x,_ in s]
        if 0x814fc64 not in a: continue
        j=a.index(0x814fc64); d=a[j-1] if j else 0
        if d==0x8160ca8: cl[G.get(fn(a[j-2]) if j>=2 else -1,'outras condicoes')]+=1
        elif d==0x8160ccc: cl['acoes (0x815e7f0)']+=1
        else: cl['laco do despacho/outros caminhos']+=1
    print(name); [print(f'  {v*k:5.2f} ms  {kk}') for kk,v in cl.most_common()]
