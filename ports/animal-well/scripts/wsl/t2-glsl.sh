#!/bin/bash
B=$(ls /mnt/c/Users/usuario/AppData/Local/Temp/claude/1c0e685abaf23884/485e4869-c63b-47b3-8480-3ef21c30608d/scratchpad/nextos/t2/terminator2d/.nxruntime/generations/*/files/runtime/bin/terminator2d-nextos)
python3 - "$B" <<'PY'
import re,sys,collections
d=open(sys.argv[1],'rb').read()
sh=[m.group().decode() for m in re.finditer(rb'#version 100[\x09\x0a\x0d\x20-\x7e]{30,}',d)]
print('shaders GLSL ES 1.00 embutidos:', len(sh))
pre=collections.Counter(); prec=collections.Counter(); kinds=collections.Counter()
for s in sh:
    for p in set(re.findall(r'uniform \w+ ([a-z0-9]+)_\d', s)): pre[p]+=1
    prec['mediump' if 'precision mediump float' in s else 'highp' if 'precision highp float' in s else '?']+=1
    kinds['vertex' if 'gl_Position' in s else 'fragment']+=1
print('prefixos de uniform:', pre.most_common(8)); print('precisão float:', prec, kinds)
for p in ['aw','AW_']:
    print(p, 'em shaders:', sum(1 for s in sh if re.search(r'\b'+p, s)))
# o maior fragment shader, para ver o estilo da tradução
f=max((s for s in sh if 'gl_FragColor' in s), key=len); print('--- maior fragment (%d bytes), trecho:' % len(f)); print(f[:1800])
PY
