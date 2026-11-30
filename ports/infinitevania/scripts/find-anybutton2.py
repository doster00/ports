# Nome das ações (eventos do PlayerInput) ligadas a PressAnyButton, e o comportamento/esquema do PlayerInput.
import os, re
d = os.path.expanduser('~/gk/infinitevania/game/Infinitevania_Data')
lv = open(os.path.join(d, 'level0'), 'rb').read()
for m in re.finditer(rb'PressAnyButton', lv):
    s = re.findall(rb'[\x20-\x7e]{4,}', lv[m.start()-700:m.start()])
    names = [x for x in s if b'/' in x and b'[' in x]
    print(names[-1][:200] if names else s[-6:])
i = lv.find(b'WarningsPanel, Assembly-CSharp')
pre = re.findall(rb'[\x20-\x7e]{4,}', lv[max(0, i-30000):i])
print([x for x in pre if not x.startswith(b'Player Movement/') and len(x) < 80][:40])
