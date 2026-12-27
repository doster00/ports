#!/bin/bash
# Gera (port new), ajusta e empacota o port do Okko the Exiled (zip sem dados do jogo nem FMOD).
# WSL: tr -d '\r' < /mnt/d/Projetos/ports/okko/scripts/package.sh > /tmp/ok.sh && bash /tmp/ok.sh
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
OK=/mnt/d/Projetos/ports/okko
G=~/gk/okko/game
P=~/gk/ports/okko
PMU=~/gk/target-pmu-host/release/pmu
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
mkdir -p ~/gk/ports
if [ ! -f $P/port.toml ]; then
  cd ~/gk/ports && $PMU port new okko --route android --data "$G" > /tmp/ok-new1.txt 2>&1 || { tail -40 /tmp/ok-new1.txt; exit 1; }
  tail -25 /tmp/ok-new1.txt
fi
mkdir -p $P/hooks
tr -d '\r' < $OK/scripts/exitwatch.py > $P/exitwatch.py
tr -d '\r' < $OK/scripts/post_install.sh > $P/hooks/post_install.sh
tr -d '\r' < $OK/scripts/pre_convert.sh > $P/hooks/pre_convert.sh
# banco de classes com o PlayerSettings 6000.3.26f1 (gerado de UnityPy lzma.tpk por scripts/tpk_ps6000326.py)
T=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
python $OK/scripts/tpk_ps6000326.py "$T" $P/okko-pmu.tpk
cd $P
[ -f port.toml.orig ] || cp port.toml port.toml.orig
python3 - <<'EOF'
import re
p = 'port.toml'
s = open(p).read()
def rep(pat, new, opt=False):
    global s
    if re.search('^' + re.escape(new) + '$', s, flags=re.M):
        return
    if re.search(pat, s, flags=re.M) is None:
        if opt:
            print('opcional ausente:', pat); return
        raise SystemExit('nao achei: ' + pat)
    s = re.sub(pat, new, s, count=1, flags=re.M)
rep(r'^title = ".*"', 'title = "Okko the Exiled"')
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^genres = \[.*\]', 'genres = ["action", "platformer"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^asmpatch = ".*"', 'asmpatch = "auto"')
rep(r'^extra = .*', 'extra = ["exitwatch.py", "okko-pmu.tpk"]')
rep(r'^hooks = .*', 'hooks = {pre_convert = "hooks/pre_convert.sh", post_install = "hooks/post_install.sh"}')
# como no Infinitevania (mesmo AllIn1SpriteShader): mouse virtual só para Mouse.current não ser nulo
rep(r'^UA_POINTER = "1"$', 'UA_POINTER = "1"\nUA_POINTER_MOVE = "none"\nUA_POINTER_BUTTONS = "none"\nUA_POINTER_CURSOR = "0"', opt=True)
# o jogo pede 1024x576 ao abrir (opção de PC): sem isso a imagem fica colada embaixo no 4:3 (15/12/2026)
rep(r'^\[runtime\]$', '[runtime]\nUA_ASPECT = "16:9"')
rep(r'^desc = ".*"', 'desc = "Okko the Exiled, a 2D action platformer, on Unity\'s Android player run natively on the handheld."', opt=True)
rep(r'^inst = ".*"', 'inst = "Copy the Windows game folder (GOG) into ports/okko/gamedata/, and for sound fmodstudioapi20311android.tar.gz (FMOD Engine 2.03.11 for Android, from fmod.com) beside it. The first launch builds the game."', opt=True)
open(p, 'w').write(s)
EOF
diff port.toml.orig port.toml || true
find "$P" -maxdepth 1 -name '*.sh' ! -name package.sh -delete
cd ~/gk/ports && $PMU port new okko --route android --data "$G" > /tmp/ok-new2.txt 2>&1 || { tail -30 /tmp/ok-new2.txt; exit 1; }
L=$(ls "$P"/*.sh | grep -v '/package.sh$' | head -1)
echo "launcher: $L"
sed -i '/\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: gptokeyb2 misses it on some handhelds; exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
grep -n -A2 'GPTOKEYB2 "ua_host"' "$L" || echo "AVISO: linha do gptokeyb2 nao achada"
grep -n 'ua_host "$GAMEDIR"' "$L" || echo "AVISO: linha do ua_host nao achada"
bash -n "$L"
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$OK/donors \
  PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'EOF'
import zipfile
z = zipfile.ZipFile('out/okko.zip')
n = z.namelist()
print('testzip:', z.testzip())
for f in ('okko/exitwatch.py', 'okko/port.env', 'okko/setup/hooks/post_install', 'okko/setup/hooks/pre_convert', 'okko/okko-pmu.tpk'):
    print('ok' if f in n else 'FALTA', f)
print('launcher:', [x for x in n if x.endswith('.sh') and '/' not in x])
print('donor:', [x for x in n if 'donor' in x])
bad = [x for x in n if x.lower().endswith(('.assets', '.ress', '.resource', '.bank')) or 'fmod' in x.lower() and x.endswith('.so')
       or x.endswith(('Assembly-CSharp.dll', 'globalgamemanagers', 'steam_api64.dll'))]
print('arquivos do jogo/FMOD no zip (deve ser vazio):', bad)
EOF
mkdir -p $OK/dist
cp out/okko.zip $OK/dist/
ls -la $OK/dist/okko.zip
