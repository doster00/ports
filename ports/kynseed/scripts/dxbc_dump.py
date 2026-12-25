import sys,glob,os,struct,subprocess,re,collections
fxc=glob.glob(r'C:/Program Files (x86)/Windows Kits/10/bin/*/x64/fxc.exe')[0]
out='fx/dis'; os.makedirs(out,exist_ok=True); ops=collections.Counter()
for f in sorted(glob.glob('content/*.xnb')):
    b=open(f,'rb').read(); i=0;k=0
    if b[5]&0xC0: print(f,'compressed')
    while (i:=b.find(b'DXBC',i))>=0:
        n=struct.unpack('<I',b[i+24:i+28])[0]; p=f'{out}/{os.path.basename(f)[:-4]}_{k}'
        open(p+'.dxbc','wb').write(b[i:i+n]); subprocess.run([fxc,'/nologo','/dumpbin',p+'.dxbc','/Fc',p+'.asm'],capture_output=True)
        t=open(p+'.asm').read()
        for l in t.splitlines():
            m=re.match(r'\s*([a-z]\w*)',l)
            if m and not l.startswith('//'): ops[m[1]]+=1
        k+=1;i+=n
    if k: print(os.path.basename(f),k,b[b.find(b'MGFX'):][:6])
print(ops)
