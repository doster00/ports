import sys,re,collections
# soma a memória anônima do smaps por dono: jogo (endereços do guest), qemu, Mesa/bibliotecas ARM
g=collections.Counter(); big=[]; r=None
for l in open(sys.argv[1]):
    m=re.match(r'([0-9a-f]+)-([0-9a-f]+) \S+ \S+ \S+ \S+\s*(.*)',l)
    if m: r=(int(m[1],16),int(m[2],16),m[3]); continue
    if l.startswith('Anonymous:'):
        k=int(l.split()[1]); a=r[0]
        o='guest-imagem' if a<0x10000000 else 'guest-heap' if 0x300000000<=a<0x4000000000 else 'mesa/libs' if 0x4000000000<=a<0x500000000000 else 'qemu'
        g[o]+=k; big.append((k,hex(a),hex(r[1]),o,r[2]))
print({k:round(v/1024) for k,v in g.items()}); print(*sorted(big,reverse=True)[:9],sep='\n')
