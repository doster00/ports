import json
from pathlib import Path
from urllib.request import urlopen, Request
root = Path(__file__).resolve().parent / 'reference'
for repo, ref, name in [('defold/defold','574678c7d44be490d874fbed2d0ae6211feec4d9','defold-tree'), ('PortsMaster/PortMaster-New','main','portmaster-tree')]:
    url = f'https://api.github.com/repos/{repo}/git/trees/{ref}?recursive=1'
    try:
        data = json.load(urlopen(Request(url, headers={'User-Agent':'apkport-study'}),timeout=60))
        (root / (name+'.json')).write_text(json.dumps(data),encoding='utf-8')
        for e in data.get('tree',[]):
            p=e['path']
            if ('archive' in p.lower() and p.endswith('.py')) or 'weston' in p.lower():
                print(repo,p)
    except Exception as e: print(repo,e)
