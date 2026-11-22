from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import json
import subprocess
import tempfile
import xml.etree.ElementTree as ET

work = Path('/tmp/undermine-lowmem-32l0rrmv')
root = work/'undermine'
target = Path('/mnt/d/Projetos/ports/undermine/undermine-r36s-texturas50-teste-pessoal.zip')
public_folder = 'undermine-texturas50'
start_name = 'UnderMine - Texturas 50%.sh'
assert (work/'status').read_text() == '0'
assert (root/'.setup_done').exists()
assert (root/'lib/libfmod.so').is_file()
assert (root/'lib/libfmodstudio.so').is_file()
assert (root/'UnderMine.apk').is_file()
if target.exists():
    raise FileExistsError(target)

launcher = (work/'UnderMine.sh').read_text()
old = 'GAMEDIR="/$directory/ports/undermine"'
assert launcher.count(old) == 1
launcher = launcher.replace(old, f'GAMEDIR="/$directory/ports/{public_folder}"')
launcher = launcher.replace('undermine.zip, UnderMine.sh', f'{public_folder}.zip, {start_name}')
old = './ua_host "$GAMEDIR"'
assert launcher.count(old) == 1
launcher = launcher.replace(old, old+' </dev/null')

options = (root/'port.env').read_text() + '''
# Personal R36S benchmark.
[ -n "${UA_ASPECT+x}" ] || export UA_ASPECT=16:9
[ -n "${UA_RENDER_SIZE+x}" ] || export UA_RENDER_SIZE=512x288
[ -n "${UA_FPS+x}" ] || export UA_FPS=5
'''
for script in (launcher, options):
    subprocess.run(['bash','-n'], input=script.encode(), check=True)
exitwatch = (root/'exitwatch.py').read_bytes().replace(b'open("/proc/%s/comm" % p).read().strip() != "ua_host"', b'open("/proc/%s/comm" % p, "rb").read().strip() != b"ua_host"')
compile(exitwatch, 'exitwatch.py', 'exec')
metadata = json.loads((root/'port.json').read_text())
metadata['name'] = f'{public_folder}.zip'
metadata['items'] = [start_name, public_folder]
metadata['attr']['title'] = 'UnderMine - Texturas 50%'
metadata['attr']['inst'] = 'Instalação separada para teste pessoal no R36S.'
xml = ET.parse(root/'gameinfo.xml').getroot()
xml.find('game/path').text = './'+start_name
xml.find('game/name').text = metadata['attr']['title']
xml.find('game/image').text = f'./{public_folder}/screenshot.png'
replacements = {
    'port.env': options.encode(),
    'exitwatch.py': exitwatch,
    'port.json': (json.dumps(metadata, ensure_ascii=False, indent=2)+'\n').encode(),
    'gameinfo.xml': ET.tostring(xml, encoding='utf-8', xml_declaration=True),
}
with tempfile.NamedTemporaryFile(dir=target.parent, prefix='undermine-texturas50-', suffix='.tmp', delete=False) as f:
    stage = Path(f.name)
try:
    with ZipFile(stage, 'w', compression=ZIP_DEFLATED, compresslevel=3) as zipfile:
        zipfile.writestr(start_name, launcher)
        for file in sorted(root.rglob('*')):
            if not file.is_file():
                continue
            relative = file.relative_to(root)
            if relative.parts[0] in ('data','gamedata','setup','donor','patchlog.txt'):
                continue
            key = relative.as_posix()
            filename = public_folder+'/'+key
            if key in replacements:
                zipfile.writestr(filename, replacements[key])
            else:
                zipfile.write(file, filename)
    with ZipFile(stage) as zipfile:
        assert zipfile.testzip() is None
        for name in ('.setup_done','UnderMine.apk','lib/libfmod.so','lib/libfmodstudio.so','ua_host','port.env','port.json'):
            assert public_folder+'/'+name in zipfile.namelist()
        assert not any('/gamedata/' in name or '/data/external/' in name for name in zipfile.namelist())
    stage.rename(target)
finally:
    stage.unlink(missing_ok=True)
print(target, target.stat().st_size, flush=True)
