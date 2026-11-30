#!/bin/bash
source ~/gk/venv/bin/activate
cd ~/gk/infinitevania/game/Infinitevania_Data
python3 - <<'PY'
import UnityPy
for lv in ['level3','level4','level5','level6','level7']:
    env = UnityPy.load(lv)
    for o in env.objects:
        if o.type.name != 'GameObject': continue
        g = o.read_typetree()
        if g['m_Name'] in ('Game Camera', 'Game Camera (1)'):
            print(lv, repr(g['m_Name']), 'tag', g['m_Tag'], 'active', g['m_IsActive'])
PY
