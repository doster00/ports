import struct,zlib,mmap,sys
F=open('D:/Projetos/ports/lonefungus/gamedata/switch/romfs.section','rb'); M=mmap.mmap(F.fileno(),0,access=mmap.ACCESS_READ)
B=0x1000; E=B+0x2936ef38
def chunks(d,p,e):
    while p+8<=e:
        i,f,n=struct.unpack_from('<HHI',d,p); p+=8; yield i,f,p,n; p+=n
        if i==0x7f7f: break
def data(d,f,p,n):
    if f==1:
        u,c=struct.unpack_from('<II',d,p); return zlib.decompress(d[p+8:p+8+c])
    return bytes(d[p:p+n])
def frames():
    r=[]
    for i,f,p,n in chunks(M,B+0x10,E):
        if i==0x3333: r.append({a:(g,q,m) for a,g,q,m in chunks(M,p,p+n)})
    return r
def get(fr,a): return data(M,*fr[a]) if a in fr else b''
