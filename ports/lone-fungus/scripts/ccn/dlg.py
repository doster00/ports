import sys; sys.path.insert(0,'D:/Projetos/ports/lonefungus/scripts/ccn')
import re
from names import names as NM
from expr import *
import io,contextlib
k=int(sys.argv[1]); want=set(map(int,sys.argv[2].split(',')))
G=dec(k); ids=[]
def objs(A): return [struct.unpack_from('<H',a,6)[0] for a in A]
def refs(a):
    return False
for g,C,A in G:
    if want & set(objs(C)+objs(A)): ids.append(g)
b=io.StringIO()
with contextlib.redirect_stdout(b): show(G,set(ids))
s=b.getvalue()
s=re.sub(r'#(\d+)',lambda m:'#'+m[1]+'<'+(NM[int(m[1])] if int(m[1])<len(NM) else '?')+'>',s)
def h(m):
    try: return repr(bytes.fromhex(m[2]).split(b'\0')[0].decode())
    except Exception: return m[0]
s=re.sub(r'<(-1\.3) ([0-9a-f]+)>',h,s)
print(len(G),len(ids)); print(s)
