#!/usr/bin/env python3
"""Funcoes dentro da secao D3D (e outras de biblioteca) chamadas pelo codigo do jogo e sem substituta no game.toml; mostra tambem leituras diretas do device."""
import importlib.util,os,re,struct,collections,sys
H=os.path.dirname(os.path.abspath(__file__)); sp=importlib.util.spec_from_file_location('xd',H+'/dis.py'); m=importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
sym={}
for l in open(os.path.expanduser('~/hp1/config/game.toml')):
    k=re.match(r'^(\w+)\s*=\s*0x([0-9A-Fa-f]+)',l)
    if k: sym[int(k[2],16)]=k[1]
LIBS={'D3D':(0x190740,0x1A3B00),'XGRPH':(0x1A3C00,0x1A5CFC),'DSOUND':(0x1A5D00,0x1C37F4),'XMV':(0x1C3800,0x1EB5AC),'XPP':(0x1F4220,0x1FA4D4)}
lib=lambda a:next((n for n,(x,y) in LIBS.items() if x<=a<y),None)
hit=collections.defaultdict(list)
for v,vs,r,rs,f in m.SEC:
    if not f&4 or lib(v): continue
    b=m.d[r:r+rs]
    for mm in re.finditer(b'[\xe8\xe9]',b):
        p=mm.start()
        if p+5>len(b): continue
        t=(v+p+5+struct.unpack_from('<i',b,p+1)[0])&0xffffffff
        if lib(t): hit[t].append(v+p)
for t in sorted(hit):
    fim=''; n=0
    for i in m.md.disasm(m.at(t,0x600),t):
        n+=1
        if i.mnemonic=='ret': fim='ret '+i.op_str; break
    if t in sym: continue
    if len(hit[t])<1 or n<2: continue
    print('%-6s %06X  %3dx  %-8s de %s'%(lib(t),t,len(hit[t]),fim,' '.join('%X'%x for x in hit[t][:4])))
print('conhecidas chamadas:',sum(t in sym for t in hit))
