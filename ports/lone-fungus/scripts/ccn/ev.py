# decodificador do 0x333d (ERev/...): lista grupos com condições/ações em inteiros crus
from ccn import *
def groups(d):
    assert d[:4]==b'ER>>',d[:16]
    p=4; out=[]; ev=b''
    mo,mp,np=struct.unpack_from('<HHH',d,p); p+=6; p+=34
    nq=struct.unpack_from('<H',d,p)[0]; p+=2
    q=[]
    for _ in range(nq): q.append(struct.unpack_from('<HH',d,p)); p+=4
    while p<len(d):
        t=d[p:p+4]; p+=4
        if t==b'ERes': n,=struct.unpack_from('<i',d,p); p+=4; out.append(('n',n))
        elif t==b'ERev':
            n,=struct.unpack_from('<i',d,p); p+=4; ev+=d[p:p+n]; p+=n
        elif t==b'<<ER': break
        elif t==b'ERop': p+=4
        else: raise SystemExit((t,p,d[p-16:p+32]))
    return q,ev,out
