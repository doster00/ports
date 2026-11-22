import json
from pathlib import Path
from urllib.request import urlopen
root=Path(__file__).resolve().parent/'reference'
tree=json.load(urlopen('https://api.github.com/repos/defold/extender/git/trees/dev?recursive=1'))
paths=[e['path'] for e in tree['tree'] if e['path'].endswith(('.py','.sh')) and ('client' in e['path'] or 'build' in e['path'])]
print('\n'.join(paths))
for p in ['client/README.md','server/README.md','server/src/main/java/com/defold/extender/ExtenderController.java']:
    try: (root/p.replace('/','_')).write_bytes(urlopen('https://raw.githubusercontent.com/defold/extender/dev/'+p).read())
    except Exception as e: print(p,e)
