#!/bin/bash
# Retoma só o empacotamento (port new já feito em ~/gk/ports/haiku). WSL: tr -d '\r' < pack-only.sh > /tmp/p.sh && bash /tmp/p.sh
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet"
HK=/mnt/d/Projetos/ports/haiku
cd ~/gk/ports/haiku
rm -rf out
PMUNITY=~/gk/portmaster-unity DONORS=$HK/donors PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python \
  bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'PY'
import zipfile
z = zipfile.ZipFile('out/haiku.zip'); n = z.namelist()
print('testzip:', z.testzip())
for f in ('haiku/setup/hooks/post_install.sh', 'haiku/exitwatch.py', 'haiku/port.env'):
    print('ok' if f in n else 'FALTA', f)
print('launcher:', [x for x in n if x.endswith('.sh') and '/' not in x])
print('donor:', [x for x in n if 'donor' in x])
bad = [x for x in n if x.lower().endswith(('.assets', '.ress', '.bank')) or ('fmod' in x.lower() and x.endswith('.so'))
       or x.endswith(('Assembly-CSharp.dll', 'globalgamemanagers'))]
print('arquivos do jogo/FMOD no zip (deve ser vazio):', bad)
PY
cp out/haiku.zip $HK/ && ls -la $HK/haiku.zip
