import sys,struct,math,collections
d=open(sys.argv[1],'rb').read();pe=struct.unpack_from('<I',d,60)[0];n=struct.unpack_from('<H',d,pe+6)[0];o=pe+24+struct.unpack_from('<H',d,pe+20)[0]
ep=struct.unpack_from('<I',d,pe+40)[0];print('entry',ep)
for i in range(n):
    nm=d[o+i*40:o+i*40+8].rstrip(b'\0');vs,va,rs,rp=struct.unpack_from('<IIII',d,o+i*40+8)
    b=d[rp:rp+rs];h=-sum(c/len(b)*math.log2(c/len(b)) for c in collections.Counter(b).values()) if b else 0
    print(nm,va,vs,'entropy %.2f'%h,'<== ENTRY' if va<=ep<va+vs else '')
    if va<=ep<va+vs:print(d[rp+ep-va:rp+ep-va+16].hex())
