import json
from pathlib import Path
from urllib.request import urlopen
root=Path(__file__).resolve().parent/'reference'
tree=json.load(urlopen('https://api.github.com/repos/defold/extender/git/trees/dev?recursive=1'))
for e in tree['tree']:
    p=e['path']
    if p.endswith('ExtenderClient.java') or p.endswith('build.sh') and 'testproject_appmanifest' in p:
        data=urlopen('https://raw.githubusercontent.com/defold/extender/dev/'+p).read()
        (root/Path(p).name).write_bytes(data)
        print(p)
