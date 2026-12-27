# Uso: python3 -I elf-bind-check.py <elf64> : secoes, entropia e onde cai o ponto de entrada
import struct,sys,math,collections,re
d=open(sys.argv[1],'rb').read()
entry=struct.unpack_from('<Q',d,24)[0]; shoff=struct.unpack_from('<Q',d,40)[0]
n,sx=struct.unpack_from('<HH',d,60)
S=[struct.unpack_from('<IIQQQQIIQQ',d,shoff+i*64) for i in range(n)]
st=S[sx][4]
print('entry',hex(entry))
for s in S:
    if s[1] in(0,8) or not s[5]: continue
    b=d[s[4]:s[4]+s[5]]; nm=d[st+s[0]:d.index(b'\0',st+s[0])].decode()
    e=-sum(v/len(b)*math.log2(v/len(b)) for v in collections.Counter(b).values())
    print(f"{nm:22}{s[3]:#12x}{s[5]:>11} entropia {e:.2f}",'<== ENTRY' if s[3]<=entry<s[3]+s[5] else '')
    if nm=='.bind': print('   strings:',[x.decode() for x in re.findall(rb'[ -~]{6,}',b)][:40])
