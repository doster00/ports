from ev import *
# imprime condições/ações de rolagem/tela: num de sistema (-3 = tempo de execução/storyboard)
fr=frames()
def dec(k):
    d=get(fr[k],0x333d); q,e,_=groups(d); p=0; g=0; out=[]
    while p<len(e):
        sz=struct.unpack_from('<h',e,p)[0]; n=-sz
        if n<=0: break
        nc,na=e[p+2],e[p+3]; q2=p+16; C=[];A=[]
        for _ in range(nc): s=struct.unpack_from('<H',e,q2)[0]; C.append(e[q2:q2+s]); q2+=s
        for _ in range(na): s=struct.unpack_from('<H',e,q2)[0]; A.append(e[q2:q2+s]); q2+=s
        out.append((g,C,A)); g+=1; p+=n
    return out
