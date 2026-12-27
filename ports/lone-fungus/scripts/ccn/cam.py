from expr import *
import sys
k=int(sys.argv[1]); o=int(sys.argv[2]); G=dec(k); ids=[]
for g,C,A in G:
    for a in A:
        t,n,oi=struct.unpack_from('<hhH',a,2)
        if oi==o and (t,n) in((2,1),(2,2),(2,3)): ids.append(g)
show(G,set(ids))
