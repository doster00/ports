import json
from pathlib import Path
root = Path(__file__).resolve().parent
data=json.loads((root/'reference/defold-tree.json').read_text())
for e in data['tree']:
    p=e['path']
    if any(s in p.lower() for s in ['archive', 'appmanifest', 'wscript', 'font']) and (p.endswith(('.py','.java','.cpp','.appmanifest')) or p.endswith('wscript')):
        if 'archive' in p.lower() or 'appmanifest' in p or p.endswith('engine/wscript') or p.endswith('gamesys/wscript'):
            print(p)
