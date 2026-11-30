#!/bin/bash
# Gera (port new), ajusta e empacota o port do Raider Kid and the Ruby Chest (zip sem dados do jogo).
# WSL: tr -d '\r' < /mnt/d/Projetos/ports/raiderkid/scripts/package.sh > /tmp/rk.sh && bash /tmp/rk.sh
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
RK=/mnt/d/Projetos/ports/raiderkid
G=~/gk/raiderkid/game
P=~/gk/ports/raiderkid
PMU=~/gk/target-pmu-host/release/pmu
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
mkdir -p ~/gk/ports
if [ ! -f $P/port.toml ]; then
  cd ~/gk/ports && $PMU port new raiderkid --data "$G" > /tmp/rk-new1.txt 2>&1 || { tail -40 /tmp/rk-new1.txt; exit 1; }
  tail -25 /tmp/rk-new1.txt
fi
tr -d '\r' < $RK/scripts/exitwatch.py > $P/exitwatch.py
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
rep(r'^title = ".*"', 'title = "Raider Kid and the Ruby Chest"')
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^genres = \[.*\]', 'genres = ["action", "adventure"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^asmpatch = ".*"', 'asmpatch = "auto"')
rep(r'^extra = .*', 'extra = ["exitwatch.py"]')
open(p, 'w').write(s)
EOF
diff port.toml.orig port.toml || true
# regenera a pasta do port a partir do port.toml (o launcher leva o nome do título: tira o antigo)
find "$P" -maxdepth 1 -name '*.sh' ! -name package.sh -delete
cd ~/gk/ports && $PMU port new raiderkid --data "$G" > /tmp/rk-new2.txt 2>&1 || { tail -30 /tmp/rk-new2.txt; exit 1; }
# launcher: ua_host sem terminal (o Unity trava lendo o tty no R36S) e o vigia de Select+Start
L=$(ls "$P"/*.sh | grep -v '/package.sh$' | head -1)
echo "launcher: $L"
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: gptokeyb2 misses it on some handhelds; exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
grep -n -A2 'GPTOKEYB2 "ua_host"' "$L" || echo "AVISO: linha do gptokeyb2 nao achada"
grep -n 'ua_host "$GAMEDIR"' "$L" || echo "AVISO: linha do ua_host nao achada"
bash -n "$L"
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$RK/donors \
  PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'EOF'
import zipfile
z = zipfile.ZipFile('out/raiderkid.zip')
n = z.namelist()
print('testzip:', z.testzip())
for f in ('raiderkid/exitwatch.py', 'raiderkid/port.env'):
    print('ok' if f in n else 'FALTA', f)
print('launcher:', [x for x in n if x.endswith('.sh') and '/' not in x])
print('donor:', [x for x in n if 'donor' in x])
bad = [x for x in n if x.lower().endswith(('.assets', '.ress', '.resource', '.bank')) or x.endswith(('Assembly-CSharp.dll', 'globalgamemanagers', 'steam_api64.dll'))]
print('arquivos do jogo no zip (deve ser vazio):', bad)
EOF
mkdir -p $RK/dist
cp out/raiderkid.zip $RK/dist/
ls -la $RK/dist/raiderkid.zip
