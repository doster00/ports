"""Compara o shader original (transcrito linha a linha do GLSL convertido) com o substituto, em float32 (numpy)."""
import numpy as np
f=np.float32; r=np.random.default_rng(1); N=400000
def A(x): return np.asarray(x,f)
def orig(t,C,adj,rmin,rmax,sat):
    x,y,z=t.T; g=(y>=z).astype(f)
    a=np.stack([z,y,f(-1)+0*x,f(0.666666687)+0*x],1); b=np.stack([y-z,z-y,f(1)+0*x,f(-1)+0*x],1)
    # xyzw <- u3*u1.xywz + u0.xywz ; depois u1.z = u0.w
    u0=g[:,None]*b[:,[0,1,3,2]]+a[:,[0,1,3,2]]; u1z=u0[:,3].copy()
    s=(x>=u0[:,0]).astype(f); u0=u0.copy(); u0[:,3]=x
    u1=np.stack([u0[:,3],u0[:,1],u1z,u0[:,0]],1)-u0
    u0=s[:,None]*u1[:,[1,2,0,3]]+u0[:,[1,2,0,3]]
    d=u0[:,2]-np.minimum(u0[:,0],u0[:,3]); h=np.abs((u0[:,3]-u0[:,0])/(d*f(6)+f(1e-10))+u0[:,1])
    m=((h>=rmin)&(rmax>=h)).astype(f); S=d/(u0[:,2]+f(1e-10)); V=u0[:,2]
    S=np.clip(adj[1]*m+S,0,1); V=np.clip(adj[2]*m+V,0,1); H=adj[0]*m+h
    k=H[:,None]+A([1,0.666666687,0.333333343]); k=k-np.floor(k); k=np.clip(np.abs(k*f(6)-f(3))-f(1),0,1)-f(1)
    p=S[:,None]*k+f(1); c=p*V[:,None]; lo=2*C*c; i=(-V[:,None])*p+f(1); hi=c+(i-2*(1-C)*i)
    o=np.where(C>f(.5),hi,lo); l=(o@A([.3,.59,.11]))[:,None]
    return (o+(1-sat)*(l-o)) if sat<1 else o
def novo(t,C,adj,rmin,rmax,sat):
    c=t
    if adj.any():
        R,G,B=t.T; w=G>=B; px=np.where(w,G,B); py=np.where(w,B,G); pz=np.where(w,f(0),f(-1)); pw=np.where(w,f(-0.333333343),f(0.666666687))
        w=R>=px; qx=np.where(w,R,px); qy=py; qz=np.where(w,pz,pw); qw=np.where(w,px,R)
        d=qx-np.minimum(qw,qy); h=np.abs(qz+(qw-qy)/(f(6)*d+f(1e-10))); m=(h>=rmin)&(rmax>=h)
        S=np.clip(d/(qx+f(1e-10))+adj[1]*m,0,1); V=np.clip(qx+adj[2]*m,0,1); H=h+adj[0]*m
        k=H[:,None]+A([1,0.666666687,0.333333343]); k=k-np.floor(k); k=np.clip(np.abs(k*f(6)-f(3))-f(1),0,1)
        c=V[:,None]*(S[:,None]*(k-1)+1)
    o=np.where(C>f(.5),1-2*(1-C)*(1-c),2*C*c)
    if sat<1: l=(o@A([.3,.59,.11]))[:,None]; o=l*(1-sat)+o*sat
    return o
q=lambda v: np.rint(np.clip(v,0,1)*255).astype(int)
for nome,adjs in (('ajuste 0',[(0,0,0)]*60),('ajuste !=0',[tuple(r.uniform(-1,1,3)) for _ in range(60)])):
    worst=0; dif=0; tot=0
    for adj in adjs:
        t=A(r.integers(0,256,(N//20,3)))/f(255); t[:500]=t[:500,:1]; C=A(r.uniform(0,1,3)); sat=f(r.choice([1,1,r.uniform(0,1)])); rm=sorted(r.uniform(0,1,2)) if r.random()<.5 else (0,1)
        a=q(orig(t,C,A(adj),f(rm[0]),f(rm[1]),sat)); b=q(novo(t,C,A(adj),f(rm[0]),f(rm[1]),sat)); e=np.abs(a-b); worst=max(worst,e.max()); dif+=(e>0).sum(); tot+=e.size
    print(nome,'maior diferença (de 255):',worst,'valores diferentes:',dif,'de',tot)
