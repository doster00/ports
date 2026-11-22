from pathlib import Path
import os, subprocess
project=Path('/mnt/d/Projetos/ports/skul-linux')
game=project/'game-full'/'Skul The Hero Slayer'
assert (game/'Skul_Data/data.unity3d').stat().st_size > 0
repo=Path.home()/'gk/portmaster-unity'
py=Path.home()/'gk/venv/bin/python'
env=dict(os.environ,PYTHONPATH=str(repo/'convert'),PATH=':'.join([str(Path.home()/'.dotnet'),str(Path.home()/'.dotnet/tools'),os.environ['PATH']]),DOTNET_ROOT=str(Path.home()/'.dotnet'))
with (project/'port-check.txt').open('wb') as log:
    result=subprocess.run([str(py),'-m','pmunity','port','check',str(game)],cwd=repo/'convert',env=env,stdout=log,stderr=subprocess.STDOUT,timeout=360)
print('Game:',game)
print((project/'port-check.txt').read_text()[:16000],flush=True)
print('port check exit:',result.returncode)
