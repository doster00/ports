# gera src/exact-names.txt (regex de [convert.textures] exact_names) a partir de experiments/indextex.tsv: texturas cujo canal vermelho e indice de paleta
import re
R=[l.rstrip('\n').split('\t') for l in open('experiments/indextex.tsv',encoding='utf8')]
EXTRA={'RedReynis','Adamon'}              # score < 0,3 mas usadas com material de paleta
atl=set(EXTRA);solo=set();px={}
for r in R:
    s=float(r[4]);c=int(r[7]);n=r[1]
    if n.startswith('dialog_') or c<=4 or s<.3 or (r[5]=='scarab_pal_Palette' and 'scarab' not in n.lower()): continue
    m=re.match(r'sactx-.*?-Uncompressed-(.+)_ATLAS-',n)
    (atl if m else solo).add(m.group(1) if m else n)
rx='-(%s)_ATLAS-|^(%s)$'%('|'.join(map(re.escape,sorted(atl))),'|'.join(map(re.escape,sorted(solo))))
rx=rx.replace('\\-','-').replace('\\ ',' ')
open('src/exact-names.txt','w',newline='\n').write(rx)
hit=[r for r in R if re.search(rx,r[1])]
print(len(atl),'atlas',len(solo),'avulsas;',len(hit),'texturas',sum(int(r[2])*int(r[3]) for r in hit)*4/1048576,'MB em RGBA32 no jogo inteiro'); print(rx)
