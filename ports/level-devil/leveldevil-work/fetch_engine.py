import pathlib
import urllib.request

root = pathlib.Path(__file__).resolve().parent / 'engine'
root.mkdir(exist_ok=True)
sha = '574678c7d44be490d874fbed2d0ae6211feec4d9'
items = {
    'dmengine-x86_64': f'https://d.defold.com/archive/{sha}/engine/x86_64-linux/dmengine',
    'dmengine-arm64': f'https://d.defold.com/archive/{sha}/engine/arm64-linux/dmengine',
    'dmengine-headless-x86_64': f'https://d.defold.com/archive/{sha}/engine/x86_64-linux/dmengine_headless',
    'LICENSE.txt': f'https://raw.githubusercontent.com/defold/defold/{sha}/LICENSE.txt',
}
for name, url in items.items():
    path = root / name
    if not path.exists():
        try:
            with urllib.request.urlopen(url, timeout=60) as response:
                data = response.read()
            path.write_bytes(data)
            path.chmod(0o755 if name.startswith('dmengine') else 0o644)
            print(name, len(data))
        except Exception as e:
            print(name, type(e).__name__, str(e))
