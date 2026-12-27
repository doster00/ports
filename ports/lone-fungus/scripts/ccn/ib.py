import sys; sys.path.insert(0,'D:/Projetos/ports/lonefungus/scripts/ccn'); pass
from ccn import *
from names import top
from PIL import Image
b=top[0x7f7f][1]; o=b+12; R={}
while o+40<len(M):
    h,x,cs,rf,sz,w,hh=struct.unpack_from('<IIIIIHH',M,o)
    if x!=0xffffffff: break
    R[h]=(o,sz,w,hh)+struct.unpack_from('<4h',M,o+28); o+=40+sz
def lz4(s,n):
    d=bytearray(); i=0
    while i<len(s):
        t=s[i]; i+=1; l=t>>4
        if l==15:
            while 1:
                q=s[i]; i+=1; l+=q
                if q<255: break
        d+=s[i:i+l]; i+=l
        if i>=len(s): break
        of=s[i]|s[i+1]<<8; i+=2; l=(t&15)+4
        if t&15==15:
            while 1:
                q=s[i]; i+=1; l+=q
                if q<255: break
        for _ in range(l): d.append(d[-of])
    return bytes(d)
def im(h):
    o,sz,w,hh=R[h][:4]; n=struct.unpack_from('<I',M,o+40)[0]; d=lz4(bytes(M[o+44:o+40+sz]),n); return Image.frombuffer('RGBA',(w,hh),d[:w*hh*4],'raw','BGRA' if 0 else 'RGBA',0,1)
