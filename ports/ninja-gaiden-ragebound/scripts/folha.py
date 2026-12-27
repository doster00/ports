#!/usr/bin/env python3
"""Folha de contato das capturas kmsgrab 1024x768. Uso: folha.py saida.png shot-*.rgb"""
import sys,zlib,struct
fs=sorted(sys.argv[2:],key=lambda f:int(f.rsplit('-',1)[1][:-4]))
tiles=[]
for f in fs:
    p=open(f,'rb').read()
    tiles.append([b''.join(p[(y*4*1024+x*4)*3:(y*4*1024+x*4)*3+3] for x in range(256)) for y in range(192)])
rows=(len(tiles)+2)//3; blank=b'\x80'*768; w,h=768,192*rows
out=b''.join(tiles[j*3+i][y] if j*3+i<len(tiles) else blank for j in range(rows) for y in range(192) for i in range(3))
raw=b''.join(b'\0'+out[y*w*3:(y+1)*w*3] for y in range(h))
ch=lambda t,b: struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
open(sys.argv[1],'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
