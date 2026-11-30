# Procura nos dados do jogo os InputActionAssets (JSON) e os PlayerInput da cena de avisos.
import os, re
d = os.path.expanduser('~/gk/infinitevania/game/Infinitevania_Data')
for f in sorted(os.listdir(d)):
    if not (f.startswith('level') or f.endswith('.assets')): continue
    b = open(os.path.join(d, f), 'rb').read()
    for m in re.finditer(rb'PressAnyButton|"name": "[^"]*[Aa]ny[^"]*"', b):
        print(f, m.start(), b[m.start()-60:m.start()+120].replace(b'\n', b' ')[:200])
