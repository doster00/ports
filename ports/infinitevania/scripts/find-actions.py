# Acha o InputActionAsset (JSON) que contém as ações ligadas a WarningsPanel.PressAnyButton e imprime seus bindings
# e esquemas de controle; também o trecho do PlayerInput (comportamento, esquema padrão).
import os, re, json
d = os.path.expanduser('~/gk/infinitevania/game/Infinitevania_Data')
ids = ['81240121-caa8-4af1-b434-e09b', '33a1f324-5ecb-4036-a445-e39c', 'c7633aa0-6d01-4df3-a66a-f5fb', 'ca7148ad-67dc-4528-bfbd-8e69']
lv = open(os.path.join(d, 'level0'), 'rb').read()
i = lv.find(b'PressAnyButton')
print('PlayerInput perto:', re.findall(rb'[\x20-\x7e]{4,}', lv[i-1500:i-0])[-25:])
for f in sorted(os.listdir(d)):
    if not (f.endswith('.assets') or f.startswith('level')): continue
    b = open(os.path.join(d, f), 'rb').read()
    for m in re.finditer(rb'\{\s*"name": "[^"]*",\s*"maps"', b):
        s = b[m.start():]
        depth = 0
        for k, ch in enumerate(s):
            if ch == 0x7b: depth += 1
            elif ch == 0x7d:
                depth -= 1
                if depth == 0: break
        j = json.loads(s[:k+1].decode('utf-8', 'replace'))
        hit = [a for mp in j['maps'] for a in mp['actions'] if any(a['id'].startswith(x) for x in ids)]
        if not hit: continue
        print('==', f, j['name'])
        for mp in j['maps']:
            for a in mp['actions']:
                if any(a['id'].startswith(x) for x in ids):
                    bs = [(bd['path'], bd['groups']) for bd in mp['bindings'] if bd['action'] == a['name']]
                    print(' map', mp['name'], 'action', a['name'], a['type'], bs)
        print(' schemes', [(c['name'], [r['devicePath'] for r in c['devices']]) for c in j.get('controlSchemes', [])])
