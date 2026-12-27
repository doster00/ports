#!/usr/bin/env python3
"""Slain (Unity 5.3.6p1): AudioClip DecompressOnLoad (0) -> CompressedInMemory (1) em resources.assets.
So muda m_LoadType (4 bytes por clipe); musicas longas (>60 s) viram Streaming (2). Nao regrava o arquivo inteiro.
Uso: patch_audio.py entrada saida"""
import sys,struct,UnityPy
src,dst=sys.argv[1:3]
data=bytearray(open(src,'rb').read()); env=UnityPy.load(src); n=0
for o in env.objects:
    if o.type.name!='AudioClip': continue
    t=o.read_typetree()
    if t['m_LoadType']!=0: continue
    off=o.byte_start; L=struct.unpack_from('<i',data,off)[0]
    assert data[off+4:off+4+L].decode()==t['m_Name']
    p=off+4+((L+3)&~3); assert struct.unpack_from('<i',data,p)[0]==0 and struct.unpack_from('<i',data,p+4)[0]==t['m_Channels']
    struct.pack_into('<i',data,p,2 if t['m_Length']>60 else 1); n+=1
open(dst,'wb').write(data); print(n,'clipes alterados')
