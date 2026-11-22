from pathlib import Path
import json

p = Path('data/shared_prefs/com.pmunity.graveyardkeeper.v2.playerprefs.prefs')
lines = p.read_text().splitlines() if p.exists() else []
values = {'Screenmanager Resolution Width': '640', 'Screenmanager Resolution Height': '360'}
found = set()
for i, line in enumerate(lines):
    fields = line.split('\t', 2)
    if len(fields) != 3:
        continue
    kind, key, value = fields
    if kind == 's' and key == 'settings':
        settings = json.loads(value)
        settings.update(res_x=640, res_y=360)
        lines[i] = '\t'.join((kind, key, json.dumps(settings, separators=(',', ':'))))
        found.add(key)
    elif kind == 'i' and key in values:
        lines[i] = '\t'.join((kind, key, values[key]))
        found.add(key)
if 'settings' not in found:
    lines.append('s\tsettings\t{"res_x":640,"res_y":360}')
for key, value in values.items():
    if key not in found:
        lines.append('i\t' + key + '\t' + value)
p.parent.mkdir(parents=True, exist_ok=True)
tmp = p.with_suffix('.prefs.new')
tmp.write_text('\n'.join(lines)+'\n')
tmp.replace(p)
