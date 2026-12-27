"""playsum.py <captures/so-tag>...: por trecho (parado, joga): fps, mediana, p90, p99, pior, quadros > 100/200 ms, variacao, cadencia em atualizacoes de 60 Hz"""
import sys,re,statistics as st,os
for d in sys.argv[1:]:
    F=[]; S=[]
    for l in open(os.path.join(d,'frames.txt'),errors='replace'):
        p=l.split()
        if len(p)==4 and p[0]=='F': F.append((float(p[1]),float(p[2]),int(p[3])))
        elif p and p[0]=='S' and 'temp' in p: S.append((float(p[1]),int(p[p.index('pswpin')+1]),int(p[p.index('temp')+1])/1000,int(p[p.index('cpu')+1])//1000,int(p[p.index('gpu')+1])//10**6))
    M={m[0]:float(m[1]) for m in re.findall(r'MARCA (\w+) frames ([\d.]+)',open(os.path.join(d,'inject.log')).read())}
    for n,a,b in (('parado','parado','joga'),('joga','joga','fim')):
        if a not in M or b not in M: print(n,'sem marcas',M); continue
        W=[f for f in F if M[a]<=f[0]<M[b]]; x=[f[1] for f in W]; s=sorted(x); k=len(x)
        if k<5: continue
        v=sorted(abs(x[i]-x[i-1]) for i in range(1,k)); c={}
        for y in x: r=round(y/16.683); r=min(r,9); c[r]=c.get(r,0)+1
        z=[q for q in S if M[a]<=q[0]<M[b]]
        print(f"{os.path.basename(d):10s} {n:6s} {k*1000/sum(x):5.1f} fps med {st.median(x):5.1f} p90 {s[int(k*.9)]:5.1f} p99 {s[int(k*.99)]:6.1f} pior {s[-1]:6.0f} | >100 {sum(y>100 for y in x):3d} >200 {sum(y>200 for y in x):3d} de {k} | var med {st.median(v):4.1f} p90 {v[int(len(v)*.9)]:5.1f} | vbl "+" ".join(f"{r}:{100*c[r]//k}%" for r in sorted(c))+(f" | {z[0][2]:.0f}-{z[-1][2]:.0f}C cpu med {sum(q[3] for q in z)//len(z)} gpu {min(q[4] for q in z)}-{max(q[4] for q in z)} swapin {z[-1][1]-z[0][1]} gc {W[-1][2]-W[0][2]}" if z else ''))
