# roteiro do comeco: abre jogo novo, espera as cenas e, a partir de "ini", anda pela loja do Olivaras apertando A. uso: pads.py <segundos> [ini]
import sys
T=float(sys.argv[1]); t=float(sys.argv[2]) if len(sys.argv)>2 else 100
o=['%.1f-%.1f:start'%(x,x+.2) for x in range(2,14,2)]+['%.1f-%.1f:a'%(x+1,x+1.2) for x in range(2,16,2)]
d=['fwd','fwd+str','str','bwd','bwd+stl','stl','fwd+stl']; i=0
def add(a,b,k):
    for x in k.split('+'): o.append('%.1f-%.1f:%s'%(a,b,x))
while t<T:
    add(t,t+2.2,d[i%7]); add(t+2.4,t+2.6,'a'); add(t+3.0,t+3.2,'a')
    if i%4==3: add(t+.5,t+1.5,'camr')
    if i%5==0: add(t+2.8,t+2.95,'back')  # o jogo abre sozinho a tela de tarefas; back fecha (e abre)
    t+=3.6; i+=1
print(','.join(o))
