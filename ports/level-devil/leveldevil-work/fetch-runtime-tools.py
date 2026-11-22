import json
from pathlib import Path
from urllib.request import urlopen
root=Path(__file__).resolve().parent
items={
'reference/extender-client.md':'https://raw.githubusercontent.com/defold/extender/dev/README_CLIENT.md',
'reference/extender-client.py':'https://raw.githubusercontent.com/defold/extender/dev/client/extender.py',
'engine/weston_pkg_0.2.squashfs':'https://raw.githubusercontent.com/PortsMaster/PortMaster-New/main/runtimes/weston_pkg_0.2.aarch64.squashfs',
}
for name,url in items.items():
    path=root/name
    if path.exists(): continue
    try:
        with urlopen(url,timeout=60) as r: data=r.read()
        path.write_bytes(data)
        print(name,len(data),flush=True)
    except Exception as e: print(name,e,flush=True)
