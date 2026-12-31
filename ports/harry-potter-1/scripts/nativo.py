#!/usr/bin/env python3
"""Depois de traduzir: troca lacos caros do jogo por codigo do host (src/host/skin.cpp). Roda no fim de 2-gerar.sh; falha se o ponto mudou."""
import glob,os,sys
D=os.path.expanduser('~/hp1/generated/game/'); n=0
JBE='\t// 0018FC63 jbe 0x0018FEF6\n\tif ((uint16_t)ca <= (uint16_t)cb) { goto loc_0018FEF6; }\n'
JB2='\t// 0018FF5C jbe 0x0018FFB5\n\tif ((uint16_t)ca <= (uint16_t)cb) { goto loc_0018FFB5; }\n'
for f in sorted(glob.glob(D+'x86_recomp.*.cpp')):
    t=open(f,encoding='utf-8').read()
    if 'HostSkin' in t: sys.exit('ja aplicado: gere de novo')
    c=t.count(JBE)
    if not c: continue
    if t.count('loc_0018FEF6:\n')!=c or t.count(JB2)!=c: sys.exit('rotulos diferentes em '+f)
    t=t.replace(JBE,JBE+'\tif (HostSkin(ctx, base)) { goto loc_0018FEF6; }\n').replace('loc_0018FEF6:\n','loc_0018FEF6:\n\tHostSkinCheck(base);\n')
    t=t.replace(JB2,JB2+'\tif (HostSkinCopy(ctx, base)) { goto loc_0018FFB5; }\n')
    i=t.index('X86_FUNC(')
    t=t[:i]+'bool HostSkin(X86Context& ctx, uint8_t* base);\nvoid HostSkinCheck(uint8_t* base);\nbool HostSkinCopy(X86Context& ctx, uint8_t* base);\n'+t[i:]
    open(f,'w',encoding='utf-8',newline='\n').write(t); n+=c
if not n: sys.exit('laco do skinning nao encontrado')
print('skinning nativo em',n,'pontos')
