from pathlib import Path
from urllib.request import urlopen
root = Path(__file__).resolve().parent / 'reference'
root.mkdir(exist_ok=True)
sha = '574678c7d44be490d874fbed2d0ae6211feec4d9'
for p in ['engine/gamesys/src/gamesys/fontgen/fontgen.cpp', 'engine/engine/src/engine.cpp', 'engine/gamesys/src/gamesys/gamesys.cpp', 'engine/gamesys/src/gamesys/scripts/script_font.cpp', 'engine/engine/content/builtins/game.project']:
    try:
        data = urlopen(f'https://raw.githubusercontent.com/defold/defold/{sha}/{p}', timeout=30).read()
        (root / Path(p).name).write_bytes(data)
    except Exception as e:
        print(p, e)
