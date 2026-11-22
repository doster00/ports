#!/usr/bin/env python3
# Minimal read-only DEX lister: classes, fields, methods (name+proto+flags) for a package prefix.
import sys, struct, zipfile
def uleb(b,o):
    r=0;s=0
    while True:
        x=b[o];o+=1;r|=(x&0x7f)<<s;s+=7
        if x<0x80:return r,o
def mutf(b,o):
    _,o=uleb(b,o);e=b.index(b'\0',o);return b[o:e].decode('utf8','replace')
def dump(d,prefix):
    (strsz,stroff,typesz,typeoff,protosz,protooff,fieldsz,fieldoff,methsz,methoff,clssz,clsoff)=struct.unpack_from('<12I',d,0x38)
    S=lambda i:mutf(d,struct.unpack_from('<I',d,stroff+4*i)[0])
    T=lambda i:S(struct.unpack_from('<I',d,typeoff+4*i)[0])
    def P(i):
        sh,rt,po=struct.unpack_from('<3I',d,protooff+12*i)
        ps=''
        if po:
            n=struct.unpack_from('<I',d,po)[0]
            ps=''.join(T(struct.unpack_from('<H',d,po+4+2*k)[0]) for k in range(n))
        return '('+ps+')'+T(rt)
    def M(i):
        c,p,n=struct.unpack_from('<HHI',d,methoff+8*i);return T(c),S(n),P(p)
    def F(i):
        c,t,n=struct.unpack_from('<HHI',d,fieldoff+8*i);return T(t),S(n)
    for ci in range(clssz):
        cd=struct.unpack_from('<8I',d,clsoff+32*ci)
        name=T(cd[0])
        if not name.startswith(prefix):continue
        sup=T(cd[2]) if cd[2]!=0xffffffff else ''
        print(f'class {name} extends {sup}')
        if not cd[6]:continue
        o=cd[6]
        sf,iff,dm,vm=[0]*4
        sf,o=uleb(d,o);iff,o=uleb(d,o);dm,o=uleb(d,o);vm,o=uleb(d,o)
        for cnt,kind in ((sf,'sfield'),(iff,'field')):
            idx=0
            for _ in range(cnt):
                di,o=uleb(d,o);fl,o=uleb(d,o);idx+=di
                t,n=F(idx);print(f'  {kind} {n}: {t}')
        for cnt,kind in ((dm,'direct'),(vm,'virtual')):
            idx=0
            for _ in range(cnt):
                di,o=uleb(d,o);fl,o=uleb(d,o);co,o=uleb(d,o);idx+=di
                _,n,p=M(idx);print(f'  {kind} {"native " if fl&0x100 else ""}{n}{p}')
z=zipfile.ZipFile(sys.argv[1])
for n in z.namelist():
    if n.endswith('.dex'):
        print('##',n);dump(z.read(n),sys.argv[2])
