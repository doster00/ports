#!/usr/bin/env python3
"""Acha símbolos exportados do sdk pelo trecho do nome e desmonta. Uso: sdksym.py <trecho> [tam hex] [--dis]"""
import sys,struct,subprocess
D='//wsl.localhost/Ubuntu-26.04~/lf/data/'
R=open(D+'sdk.rodata.seg','rb').read(); T=open(D+'sdk.text.seg','rb').read()
k=sys.argv[1].encode(); tam=int(sys.argv[2],16) if len(sys.argv)>2 else 0
# dynsym: a maior sequência de entradas de 24 bytes; dynstr: começa em \0 antes do 1º nome. Localiza pelo MOD0/dynamic seria mais limpo, mas a data não está mapeada aqui.
alvo=R.find(k); assert alvo>0,'nome não achado'
ini=alvo
# início da dynstr: recua enquanto houver nomes imprimíveis separados por \0 simples
while ini>0 and (R[ini-1]!=0 or R[ini-2]!=0) and (R[ini-1]==0 or 32<R[ini-1]<127): ini-=1
ini-=1
print('dynstr',hex(ini)); nomes={}
p=alvo
while p>0:
    s=R.rfind(b'\0',0,p)+1; e=R.find(b'\0',p); nomes[s-ini]=(s,R[s:e].decode()); p=R.find(k,e)
import re
for off in range(0,len(R)-24,8):
    n,info,oth,shn,val,sz=struct.unpack_from('<IBBHQQ',R,off)
    if n in nomes and info in(0x12,0x22,0x02) and shn and 0<val<len(T) and sz<0x4000:
        print(hex(val),hex(sz),nomes[n][1])
        if tam:
            import capstone
            for x in capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_ARM).disasm(T[val:val+min(tam,sz or tam)],val): print('  %x %s %s'%(x.address,x.mnemonic,x.op_str))
