#!/usr/bin/env python3
"""Lista chamadas (bl) de uma função e o provável início dela. Uso: func.py <end>"""
import struct,sys
from pathlib import Path
T=(Path(__file__).resolve().parent.parent/'build/guest/main.text.seg').read_bytes(); w=lambda a:struct.unpack_from('<I',T,a)[0]
for s in sys.argv[1:]:
    a=int(s,16); b=a
    while b>0 and not(w(b)&0xffc003ff==0xd10003ff or w(b)&0xffc07fff==0xa9807bfd): b-=4
    c=a
    while w(c)!=0xd65f03c0 and w(c)!=0: c+=4
    print(f'{a:#x}: início ~{b:#x}, ret {c:#x}')
