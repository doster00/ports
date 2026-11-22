import json
import os
import shlex
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

source = Path('/mnt/d/Projetos/ports/undermine')
repo = Path.home() / 'gk/portmaster-unity'
work = Path(tempfile.mkdtemp(prefix='undermine-lowmem-', dir='/tmp'))
(work / 'baseline').mkdir()
with ZipFile(source / 'undermine.zip') as archive:
    archive.extractall(work)
with ZipFile(source / 'undermine-r36s-teste-pessoal.zip') as archive:
    for name in archive.namelist():
        if name.startswith('undermine/gamedata/') and ('/UnderMine_Data/' in name or name.endswith('fmodstudioapi20107android.tar.gz')):
            archive.extract(name, work)

game = work / 'undermine'
setup = game / 'setup'
recipe = setup / 'convert.json'
original = json.loads(recipe.read_text())
(work / 'baseline' / 'convert.json').write_text(recipe.read_text())
original['textures'] = {
    'scale': 0.5,
    'block': [4, 4],
    'sharp_names': r'(?i)(font|glyph|tmpro|sdf|textmesh|typeface|dejavu|liberation|arial)',
    'scale_sharp': 1.0,
    'sharp_block': [4, 4],
    'threads': 4,
}
recipe.write_text(json.dumps(original, indent=1)+'\n')
(work / 'textures50.json').write_text(recipe.read_text())
# Run the same converter binary as the R36S via binfmt. Use the local x64 Mono patcher to save emulation time.
asm = setup / 'asmpatch'
asm.unlink()
asm.write_text('#!/bin/sh\nexec '+shlex.quote(str(Path.home()/'.dotnet/dotnet'))+' '+shlex.quote(str(repo/'tools/asmpatch/out/any/asmpatch.dll'))+' "$@"\n')
for name in ('pmu','asmpatch','patchscript'):
    (setup / name).chmod(0o755)
setup_options = game / 'setup.txt'
setup_options.write_text(setup_options.read_text().replace('keep_installers=0','keep_installers=1'))
print(work, flush=True)
environment = dict(os.environ, GAMEDIR=str(game), DEVICE_ARCH='aarch64', controlfolder=str(work), DOTNET_ROOT=str(Path.home()/'.dotnet'))
with (work / 'build.log').open('wb') as log:
    process = subprocess.run(['bash', str(setup/'patchscript')], cwd=game, env=environment, stdout=log, stderr=subprocess.STDOUT)
print('setup exit:', process.returncode, flush=True)
with (work / 'status').open('w') as status:
    status.write(str(process.returncode))
raise SystemExit(process.returncode)
