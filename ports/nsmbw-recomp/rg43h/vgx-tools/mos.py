import zlib,struct,sys,os
d=sys.argv[1]; ids=[int(x) for x in sys.argv[2].split(',')]
def load(f):
    b=open(f,'rb').read(); p=b.split(b'\n',3); w,h=map(int,p[1].split()); return w,h,p[3]
imgs=[load(os.path.join(d,'vgxseq_%03d.ppm'%i)) for i in ids]
w,h=320,228; W,H=w*2,h*2
rows=[]
for Y in range(H):
    r=bytearray()
    for X in range(W):
        k=(Y//h)*2+(X//w); iw,ih,px=imgs[k]; x=(X%w)*2; y=ih-1-(Y%h)*2
        o=(y*iw+x)*3; r+=px[o:o+3]
    rows.append(b'\x00'+bytes(r))
def ch(t,x): c=struct.pack('>I',len(x))+t+x; return c+struct.pack('>I',zlib.crc32(t+x)&0xffffffff)
open(os.path.join(d,'mosaico.png'),'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(b''.join(rows)))+ch(b'IEND',b''))
