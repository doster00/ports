#!/usr/bin/env python3
"""Slain: passo de fisica e teto por quadro em globalgamemanagers (TimeManager), no lugar, 8 bytes.
Uso: patch_time.py entrada saida PASSO MAXIMO   (original 0.01 0.15)"""
import sys,struct,UnityPy
src,dst,fx,mx=sys.argv[1:5]
d=bytearray(open(src,'rb').read())
for o in UnityPy.load(src).objects:
    if o.type.name=='TimeManager':
        p=o.byte_start; a=struct.unpack_from('<3f',d,p); assert abs(a[0]-.01)<1e-6 and abs(a[1]-.15)<1e-6,a
        struct.pack_into('<2f',d,p,float(fx),float(mx)); print('era',a,'agora',struct.unpack_from('<3f',d,p))
open(dst,'wb').write(d)
