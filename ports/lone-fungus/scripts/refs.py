#!/usr/bin/env python3
"""Acha no main quem referencia endereços (adrp+add/ldr/str, adr) ou chama funções (bl/b). Uso: refs.py <end hex> [...]"""
import struct,sys
from pathlib import Path
T=(Path(__file__).resolve().parent.parent/'build/guest/main.text.seg').read_bytes()
W=struct.unpack(f'<{len(T)//4}I',T); alvo={int(a,16) for a in sys.argv[1:]}; reg={}
sx=lambda v,b:v-(1<<b) if v>>(b-1)&1 else v
for i,w in enumerate(W):
    a=i*4
    if w>>26 in(0x25,5):
        t=a+sx(w&0x3ffffff,26)*4
        if t in alvo: print(f'{a:#x} {"bl" if w>>31 else "b"} {t:#x}')
    elif w&0x9f000000==0x90000000: reg[w&31]=((a>>12)+sx((w>>5&0x7ffff)<<2|w>>29&3,21))<<12
    elif w&0x9f000000==0x10000000:
        t=a+sx((w>>5&0x7ffff)<<2|w>>29&3,21)
        if t in alvo: print(f'{a:#x} adr {t:#x}')
    elif w&0xffc00000==0x91000000 and (w>>5&31) in reg:
        t=reg[w>>5&31]+(w>>10&0xfff)
        if t in alvo: print(f'{a:#x} add {t:#x}')
    elif w&0x3b000000==0x39000000 and (w>>5&31) in reg:
        t=reg[w>>5&31]+((w>>10&0xfff)<<((w>>30)|(4 if w>>26&1 and w>>23&1 else 0)))
        if t in alvo: print(f'{a:#x} {"ldr" if w>>22&3 else "str"} {t:#x}')
