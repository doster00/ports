from pathlib import Path
from urllib.request import urlopen
root=Path(__file__).resolve().parent/'reference'
sha='574678c7d44be490d874fbed2d0ae6211feec4d9'
paths=['engine/engine/wscript','engine/gamesys/src/gamesys/wscript','share/extender/build.yml','share/extender/variants/headless_input.appmanifest','editor/resources/templates/template.appmanifest','com.dynamo.cr/com.dynamo.cr.bob/src/com/dynamo/bob/archive/ArchiveReader.java']
for p in paths:
    try:
        data=urlopen(f'https://raw.githubusercontent.com/defold/defold/{sha}/{p}',timeout=30).read()
        (root/p.replace('/','_')).write_bytes(data)
    except Exception as e: print(p,e)
