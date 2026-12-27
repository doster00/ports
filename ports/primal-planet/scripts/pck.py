"""Leitor mínimo de .pck Godot 4 (formato 2, sem criptografia). Uso: pck.py <pck> list|cat <nome>|grep <regex-bytes>"""
import struct, sys, re
def load(p):
    f=open(p,'rb'); h=f.read(0x60); base=struct.unpack_from('<Q',h,24)[0]
    n=struct.unpack('<I',f.read(4))[0]; ent={}
    for i in range(n):
        l=struct.unpack('<I',f.read(4))[0]; name=f.read(l).rstrip(b'\0').decode()
        off,size=struct.unpack('<QQ',f.read(16)); f.read(20); ent[name]=(base+off,size)
    return f,ent
f,ent=load(sys.argv[1]); cmd=sys.argv[2]
def rd(nm):
    o,s=ent[nm]; f.seek(o); return f.read(s)
if cmd=='list':
    for k,(o,s) in ent.items(): print(s,k)
elif cmd=='cat':
    sys.stdout.buffer.write(rd(sys.argv[3]))
elif cmd=='grep':
    rx=re.compile(sys.argv[3].encode())
    for k in ent:
        if k.endswith(('.ctex','.mp3str','.scn','.res','.fontdata')) and len(sys.argv)<5: continue
        d=rd(k)
        for m in set(rx.findall(d)): print(k, m[:120])
