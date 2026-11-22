import io
import json
import pathlib
import re
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / 'apkport'))
from apkport.analyze import analyze
from apkport.plan import make_plan

source = pathlib.Path('/mnt/c/Users/<usuario>/Downloads/Level+Devil+-+NOT+A+Troll+Game_1.5.0_APKPure.xapk')
report = analyze(str(source))
(ROOT / 'analysis.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
(ROOT / 'plan.json').write_text(json.dumps(make_plan(report, 'rg3562' if False else 'rk3562'), indent=2), encoding='utf-8')
out = ROOT / 'private-game-data'
out.mkdir(exist_ok=True)
with zipfile.ZipFile(source) as outer:
    for name in outer.namelist():
        if not name.endswith('.apk'):
            continue
        with zipfile.ZipFile(io.BytesIO(outer.read(name))) as apk:
            for entry in apk.namelist():
                if entry.startswith('assets/game.'):
                    target = out / pathlib.PurePosixPath(entry).name
                    target.write_bytes(apk.read(entry))
                    print(entry, target.stat().st_size)
                    if entry.endswith('projectc'):
                        for line in apk.read(entry).decode().splitlines():
                            if re.match(r'\[|title |=|version |width |height |.*profile|.*bootstrap|.*collection|.*input|.*render|.*texture|.*engine', line):
                                print(line)
                if entry.endswith('libLevelDevil.so'):
                    data = apk.read(entry)
                    strings = re.findall(rb'[ -~]{6,}', data)
                    print('ENGINE STRINGS:', [s.decode() for s in strings if re.search(rb'Defold|^1\.\d+\.\d+$|^\w{40}$', s)][:60])
