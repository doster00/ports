#!/usr/bin/env python3
"""Resolve endereços do binário host. Uso: hostsym.py perf.txt  -> soma por função (folha, só lonefungus-nx) e chamadores do kernel; ou hostsym.py 0xEND ..."""
import sys,bisect
from collections import Counter
from elftools.elf.elffile import ELFFile
from pathlib import Path
e=ELFFile(open(Path(__file__).resolve().parent.parent/'build/bin/lonefungus-nx','rb'))
s=e.get_section_by_name('.symtab'); S=sorted((y['st_value'],y.name) for y in s.iter_symbols() if y['st_info']['type']=='STT_FUNC' or (y['st_shndx']!='SHN_UNDEF' and y['st_info']['type']=='STT_NOTYPE' and y.name[:1] not in '$')) if s else []
K=[a for a,_ in S]
def f(a):
    i=bisect.bisect_right(K,a)-1; return S[i][1]+f'+{a-S[i][0]:#x}' if i>=0 else hex(a)
def n(x):
    if x.startswith('lonefungus-nx+'): return f(int(x.split('+')[1],16)).split('+')[0]
    return x.split('+')[0]
if sys.argv[1].startswith('0x'): [print(a,f(int(a,16))) for a in sys.argv[1:]]; sys.exit()
A=Counter(); B=Counter(); I=Counter(); T=0
for l in open(sys.argv[1]):
    if l[0]!='C': continue
    _,k,c=l.split(None,2); k=int(k); T+=k; q=c.strip().split(';'); A[n(q[0])]+=k
    ch=[n(x) for x in q]
    if 'kernel' in q[0]: B[' < '.join(ch[1:4])]+=k
    for x in set(ch): I[x]+=k
print('FOLHA'); [print(f'{100*v/T:5.1f}% {k}') for k,v in A.most_common(25)]
print('KERNEL por chamador'); [print(f'{100*v/T:5.1f}% {k}') for k,v in B.most_common(15)]
print('INCLUSIVO'); [print(f'{100*v/T:5.1f}% {k}') for k,v in I.most_common(25)]
