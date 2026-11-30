#!/bin/bash
# Ajusta o port.toml, regenera e empacota o port do Haiku the Robot.
# WSL: tr -d '\r' < /mnt/d/Projetos/ports/haiku/package.sh > /tmp/hk.sh && bash /tmp/hk.sh
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
HK=/mnt/d/Projetos/ports/haiku
G="/mnt/c/Program Files (x86)/Steam/steamapps/common/Haiku the Robot"
P=~/gk/ports/haiku
mkdir -p $P/hooks
for h in post_install post_convert; do tr -d '\r' < $HK/hooks/$h.sh > $P/hooks/$h.sh; done
tr -d '\r' < $HK/exitwatch.py > $P/exitwatch.py
tr -d '\r' < $HK/grabfix-apply.py > $P/grabfix-apply.py
cp $HK/grabfix.json $P/grabfix.json
cd $P
[ -f port.toml.orig ] || cp port.toml port.toml.orig
python3 - <<'EOF'
import re
p = 'port.toml'
s = open(p).read()
def rep(pat, new):
    global s
    if re.search('^' + re.escape(new) + '$', s, flags=re.M):
        return
    if re.search(pat, s, flags=re.M) is None:
        raise SystemExit('nao achei: ' + pat)
    s = re.sub(pat, new, s, count=1, flags=re.M)
rep(r'^title = ".*"', 'title = "Haiku, the Robot"')
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^genres = \[.*\]', 'genres = ["action", "platformer"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^steps = \[.*\]', 'steps = ["shaders", "settings", "audio", "quality", "textures"]')
rep(r'^asmpatch = ".*"', 'asmpatch = "auto"')
rep(r'^hooks = .*', 'hooks = {post_convert = "hooks/post_convert.sh", post_install = "hooks/post_install.sh"}')
rep(r'^extra = .*', 'extra = ["exitwatch.py", "grabfix-apply.py", "grabfix.json"]')
open(p, 'w').write(s)
EOF
diff port.toml.orig port.toml || true
# regenera a pasta do port a partir do port.toml (o launcher leva o nome do título: tira o antigo)
find "$P" -maxdepth 1 -name '*.sh' ! -name package.sh -delete
cd ~/gk/ports && PYTHONPATH=~/gk/portmaster-unity/convert python -m pmunity port new haiku --data "$G" > /tmp/hk-new2.txt 2>&1 || { tail -30 /tmp/hk-new2.txt; exit 1; }
# launcher: ua_host sem terminal (o Unity trava lendo o tty no R36S, visto no Moonlighter) e o vigia de Select+Start
L=$(ls "$P"/*.sh | grep -v '/package.sh$' | head -1)
echo "launcher: $L"
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: gptokeyb2 misses it on some handhelds; exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
grep -n -A2 'GPTOKEYB2 "ua_host"' "$L"
grep -n 'ua_host "$GAMEDIR"' "$L"
bash -n "$L"
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$HK/donors \
  PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'EOF'
import zipfile
z = zipfile.ZipFile('out/haiku.zip')
n = z.namelist()
print(z.testzip())
for f in ('haiku/setup/hooks/post_install', 'haiku/setup/hooks/post_convert', 'haiku/exitwatch.py', 'haiku/grabfix-apply.py', 'haiku/grabfix.json', 'haiku/port.env'):
    print('ok' if f in n else 'FALTA', f)
print('launcher:', [x for x in n if x.endswith('.sh') and '/' not in x])
print('donor:', [x for x in n if 'donor' in x])
bad = [x for x in n if x.lower().endswith(('.assets', '.ress', '.bank')) or 'fmod' in x.lower() and x.endswith('.so')
       or x.endswith(('Assembly-CSharp.dll', 'globalgamemanagers'))]
print('arquivos do jogo/FMOD no zip (deve ser vazio):', bad)
EOF
cp out/haiku.zip $HK/
ls -la $HK/haiku.zip
