import sys; sys.path.insert(0,'D:/Projetos/ports/lonefungus/scripts/ccn')
from ccn import *
top={i:(f,p,n) for i,f,p,n in chunks(M,B+0x10,E)}
f,p,n=top[0x2254]; N=bytes(M[p:p+n]).split(b'\0'); names=[x.decode('latin1') for x in N]
f,p,n=top[0x2253]; H=[struct.unpack_from('<hhHHI',M,p+32*i) for i in range(n//32)]
# handle,type,flags...
if __name__=='__main__':
    print(len(names),len(H),H[:4],names[:6])
    import re
    pat=re.compile(sys.argv[1],re.I)
    for i,s in enumerate(names):
        if pat.search(s): print(i,s,H[i] if i<len(H) else '')
