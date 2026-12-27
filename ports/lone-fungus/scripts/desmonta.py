#!/usr/bin/env python3
"""Desmonta funções do main até o ret final (offsets do main). Uso: dis.py <ini>[:<tamanho máx>] ...  (capstone no Windows ou WSL)"""
import sys,struct
from pathlib import Path
import capstone
R=Path(__file__).resolve().parent.parent
T=(R/'build/guest/main.text.seg').read_bytes()
cf=R/'build/cobertura.txt'; CB={int(l,16) for l in open(cf)} if cf.exists() else set()  # '*' = início de bloco executado no qemu
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_ARM)
for a in sys.argv[1:]:
    a,_,n=a.partition(':'); a=int(a,16); n=int(n,16) if n else 0x400; far=a
    print(f'--- {a:#x}')
    for x in md.disasm(T[a:a+n],a):
        print(f"{chr(42) if x.address in CB else chr(32)}{x.address:x} {x.mnemonic} {x.op_str}")
        if x.mnemonic[:2] in('b.','cb','tb') or x.mnemonic=='b':
            t=int(x.op_str.split('#')[-1],16)
            if a<t<a+n: far=max(far,t)
        if (x.mnemonic in('ret','br') or (x.mnemonic=='b' and not a<=int(x.op_str[1:],16)<a+n)) and x.address>=far: break
