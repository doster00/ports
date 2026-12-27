import struct
g='D:/Projetos/ports/lonefungus/build/guest/main.'
R=open(g+'rodata.seg','rb').read(); D=open(g+'data.seg','rb').read(); T=open(g+'text.seg','rb').read()
M=bytearray(0x1fa000+len(D)); M[0:len(T)]=T; M[0x19a000:0x19a000+len(R)]=R; M[0x1fa000:0x1fa000+len(D)]=D
u=lambda o:struct.unpack_from('<Q',M,o)[0]
mo=struct.unpack_from('<I',M,4)[0]; dy=mo+struct.unpack_from('<i',M,mo+4)[0]
d={}; p=dy
while u(p): d.setdefault(u(p),u(p+8)); p+=16
rela,sz=d[7],d[8]; rel={}
for i in range(rela,rela+sz,24):
    o,inf,ad=struct.unpack_from('<QQq',M,i)
    if inf&0xffffffff==1027: rel[o]=ad
base=0
for i in range(0x19ccd0,0x19ccd0+0x630,8):
    v=u(i)
    if not v&1: rel[v]=u(v); base=v+8
    else:
        for b in range(63):
            if v>>(b+1)&1: a=base+b*8; rel[a]=u(a)
        base+=63*8
