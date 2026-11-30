import sys, zlib, struct
def conv(src, dst, flip=False):
    d=open(src,'rb').read()
    parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); px=parts[3]
    rows=[px[r*w*3:(r+1)*w*3] for r in range(h)]
    if flip: rows=rows[::-1]
    raw=b''.join(b'\x00'+r for r in rows)
    def chunk(t,b): return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b)&0xffffffff)
    open(dst,'wb').write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw,6))+chunk(b'IEND',b''))
    # quick stats
    import statistics
    s=[px[i] for i in range(0,len(px),997)]
    print(dst, w,h,'min',min(s),'max',max(s),'mean',round(sum(s)/len(s),1))
conv(sys.argv[1],sys.argv[2],True); conv(sys.argv[3],sys.argv[4],True)
