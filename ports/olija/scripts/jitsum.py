import re,sys
for f in sys.argv[1:]:
    L=open(f,encoding='utf-8',errors='replace').read().splitlines()
    print('###',f)
    for l in L:
        if l.startswith('[jitwarm]') or l.startswith('[jitwarm] check'): print(' ',l[:260])
    jit=[l for l in L if l.startswith('[jit] ') and 'methods,' in l]
    hit=[(float(m.group(1)),float(m.group(2))) for l in L for m in [re.match(r'\[hitch\] ([\d.]+) ms at ([\d.]+) s',l)] if m]
    big=[h for h in hit if h[0]>=1000]
    print('  travadas>=1s:',len(big),'soma %.1f s'%(sum(h[0] for h in big)/1000), ' >=100ms:',len(hit))
    for ms,t in big: print('    %7.0f ms @ %6.1f s'%(ms,t))
    tot=0
    for l in jit:
        m=re.match(r'\[jit\] (\d+) methods, ([\d.]+) ms of a ([\d.]+) ms frame at ([\d.]+) s',l)
        if m and float(m.group(3))>=1000: print('    JIT %5s métodos %7s ms num quadro de %7s ms @ %s s'%m.groups()); tot+=float(m.group(2))
    print('  JIT em quadros >=1s: %.1f s'%(tot/1000))
    for l in L:
        if l.startswith('[jit] total') or 'jit] totals' in l: last=l
    tl=[l for l in L if l.startswith('[jit]') and 'methods,' not in l]
    for l in tl[-2:]: print(' ',l[:200])
    fps=[l for l in L if l.startswith('[fps]')]
    for l in fps[-3:]: print(' ',l[:160])
