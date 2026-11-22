#!/bin/bash
# Ajusta o port.toml, regenera e empacota o port do UnderMine (WSL: tr -d '\r' < package.sh > /tmp/x.sh && bash /tmp/x.sh)
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
UM=/mnt/d/Projetos/ports/undermine
P=~/gk/ports/undermine
mkdir -p $P/hooks
for h in pre_convert post_install; do tr -d '\r' < $UM/hooks/$h.sh > $P/hooks/$h.sh; done
tr -d '\r' < $UM/umpatch.py > $P/umpatch.py
tr -d '\r' < $UM/exitwatch.py > $P/exitwatch.py
cd $P
[ -f port.toml.orig ] || cp port.toml port.toml.orig
python3 - <<'EOF'
import re
p = 'port.toml'
s = open(p).read()
def rep(pat, new):
    global s
    if re.search(pat, s, flags=re.M) is None:
        if new.split(' =')[0] in s and re.search('^' + re.escape(new) + '$', s, flags=re.M):
            return
        raise SystemExit('nao achei: ' + pat)
    s = re.sub(pat, new, s, count=1, flags=re.M)
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^genres = \[.*\]', 'genres = ["action", "rpg"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^publisher = ".*"', 'publisher = "Thorium Entertainment"')
rep(r'^release_date = ".*"', 'release_date = "2020-08-06"')
rep(r'^data_path = (false|true)', 'data_path = true')
rep(r'^asmpatch = ".*"', 'asmpatch = "auto"')
rep(r'^hooks = .*', 'hooks = {pre_convert = "hooks/pre_convert.sh", post_install = "hooks/post_install.sh"}')
rep(r'^extra = .*', 'extra = ["exitwatch.py", "umpatch.py"]')
open(p, 'w').write(s)
EOF
diff port.toml.orig port.toml || true
# regenera a pasta do port a partir do port.toml
cd ~/gk/ports && PYTHONPATH=~/gk/portmaster-unity/convert python -m pmunity port new undermine --data $UM/game/UnderMine > /tmp/um-new2.txt 2>&1 || { tail -30 /tmp/um-new2.txt; exit 1; }
# Select+Start: o gptokeyb2 não pega o combo nos RK3562; o vigia lê o evdev direto (igual ao Moonlighter)
L=$P/UnderMine.sh
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: gptokeyb2 misses it on the RK3562 handhelds; exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
grep -n -A2 'GPTOKEYB2 "ua_host"' "$L"
ls $P/undermine/setup/hooks $P/undermine/exitwatch.py
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$UM/donors \
  PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'EOF'
import zipfile
z = zipfile.ZipFile('out/undermine.zip')
n = z.namelist()
for f in ('undermine/setup/hooks/pre_convert.sh', 'undermine/umpatch.py', 'undermine/setup/hooks/post_install.sh', 'undermine/exitwatch.py', 'undermine/port.env', 'UnderMine.sh'):
    print('ok' if f in n else 'FALTA', f)
print('donor:', [x for x in n if 'donor' in x])
print('fmod no zip (deve ser vazio):', [x for x in n if 'fmod' in x.lower() and x.endswith('.so')])
EOF
cp out/undermine.zip $UM/
ls -la $UM/undermine.zip
