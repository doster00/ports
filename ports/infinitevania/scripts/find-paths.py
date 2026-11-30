# Conta os caminhos de binding (<Layout>/control) de todos os InputActionAssets e mostra os das ações "all buttons".
import os, re, collections
d = os.path.expanduser('~/gk/infinitevania/game/Infinitevania_Data')
c = collections.Counter()
for f in sorted(os.listdir(d)):
    if not (f.endswith('.assets') or f.startswith('level')): continue
    b = open(os.path.join(d, f), 'rb').read()
    for m in re.finditer(rb'<([A-Za-z0-9]+)>', b):
        c[(f, m.group(1).decode())] += 1
    for m in re.finditer(rb'all buttons', b):
        print(f, m.start(), re.findall(rb'[\x20-\x7e]{3,}', b[m.start()-80:m.start()+400])[:12])
for k, v in sorted(c.items()): print(k, v)
