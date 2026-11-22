from pathlib import Path, PurePosixPath
import os, re, shutil, subprocess, tempfile
source = Path('/mnt/c/Users/<usuario>/Downloads/Skul The Hero Slayer/skul_the_hero_slayer_v1.9.1.run')
project = Path('/mnt/d/Projetos/ports/skul-linux')
project.mkdir(exist_ok=True)
with source.open('rb') as f, tempfile.TemporaryDirectory(prefix='skul-archive-',dir='/tmp') as work:
    head = f.read(65536)
    size = int(re.search(rb'(?m)^arcsz=(\d+)',head).group(1))
    f.seek(-size,2)
    assert f.read(8) == b'Rar!\x1a\x07\x01\x00'
    f.seek(-size,2)
    rar = Path(work)/'skul.rar'
    with rar.open('wb') as out:
        shutil.copyfileobj(f,out,4*1024*1024)
    result = subprocess.run(['7z','l','-slt',str(rar)],capture_output=True,text=True,check=True)
    paths = []
    for line in result.stdout.split('----------',1)[1].splitlines():
        if not line.startswith('Path = '):
            continue
        name = line.removeprefix('Path = ')
        pure = PurePosixPath(name)
        assert not pure.is_absolute() and '..' not in pure.parts and '\\' not in name and ':' not in name, name
        paths.append(name)
    for name in paths:
        if re.search(r'(?i)globalgamemanagers|assembly-csharp|gameassembly|global-metadata|UnityPlayer|\.x86_64$|steam_api',name):
            print(name,flush=True)
    dest = project/'game'
    dest.mkdir()
    result = subprocess.run(['7z','x','-y','-o'+str(dest),str(rar)],capture_output=True,text=True)
    if result.returncode:
        print(result.stdout[-1800:],result.stderr[-1800:],flush=True)
        fallback = project/'game-unar'
        fallback.mkdir()
        subprocess.run(['unar','-f','-D','-o',str(fallback),str(rar)],check=True)
        dest = fallback
    settings = list(dest.rglob('globalgamemanagers'))
    if len(settings) != 1:
        raise RuntimeError(settings)
    game = settings[0].parent.parent
    print('Game folder:',game,flush=True)
    repo = Path.home()/'gk/portmaster-unity'
    py = Path.home()/'gk/venv/bin/python'
    env = dict(os.environ, PYTHONPATH=str(repo/'convert'), PATH=':'.join([str(Path.home()/'.dotnet'),str(Path.home()/'.dotnet/tools'),os.environ['PATH']]), DOTNET_ROOT=str(Path.home()/'.dotnet'))
    result = subprocess.run([str(py),'-m','pmunity','port','check',str(game)],cwd=repo/'convert',env=env,capture_output=True,text=True)
    (project/'port-check.txt').write_text(result.stdout+result.stderr, encoding='utf-8')
    print(result.stdout[:11500],result.stderr[:1500],flush=True)
    print('port check exit:',result.returncode,flush=True)
