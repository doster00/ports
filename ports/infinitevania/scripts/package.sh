#!/bin/bash
# Gera (port new), ajusta e empacota o port do Infinitevania (zip sem dados do jogo).
# WSL: tr -d '\r' < /mnt/d/Projetos/ports/infinitevania/scripts/package.sh > /tmp/iv.sh && bash /tmp/iv.sh
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
IV=/mnt/d/Projetos/ports/infinitevania
G=~/gk/infinitevania/game
P=~/gk/ports/infinitevania
PMU=~/gk/target-pmu-host/release/pmu
export PMUNITY_REPO=~/gk/portmaster-unity PMUNITY=~/gk/portmaster-unity
export PMU_TPK=$(python -c "import UnityPy,os;print(os.path.join(os.path.dirname(UnityPy.__file__),'resources','lzma.tpk'))")
mkdir -p ~/gk/ports
if [ ! -f $P/port.toml ]; then
  cd ~/gk/ports && $PMU port new infinitevania --data "$G" > /tmp/iv-new1.txt 2>&1 || { tail -40 /tmp/iv-new1.txt; exit 1; }
  tail -25 /tmp/iv-new1.txt
fi
mkdir -p $P/hooks
tr -d '\r' < $IV/scripts/exitwatch.py > $P/exitwatch.py
tr -d '\r' < $IV/scripts/post_install.sh > $P/hooks/post_install.sh
# fontes do patch do Assembly-CSharp (ivpatch, roda no aparelho durante o setup) e da cadência de quadros
rm -rf $P/patch && mkdir -p $P/patch/ivpatch $P/patch/vsyncpace
tr -d '\r' < $IV/patch/build.sh > $P/patch/build.sh
cp $IV/patch/ivpatch/ivpatch.csproj $IV/patch/ivpatch/Program.cs $P/patch/ivpatch/
tr -d '\r' < $IV/patch/vsyncpace/build.sh > $P/patch/vsyncpace/build.sh
cp $IV/patch/vsyncpace/vsyncpace.c $P/patch/vsyncpace/
chmod +x $P/patch/build.sh $P/patch/vsyncpace/build.sh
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
rep(r'^title = ".*"', 'title = "Infinitevania"')
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^genres = \[.*\]', 'genres = ["action", "platformer"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^asmpatch = ".*"', 'asmpatch = "auto"')
rep(r'^extra = .*', 'extra = ["exitwatch.py"]')
rep(r'^hooks = .*', 'hooks = {post_install = "hooks/post_install.sh"}')
# espaço de cor linear: superfície sRGB na janela SDL (sugestão do port check)
rep(r'^UA_POINTER = "1"$', 'UA_POINTER = "1"\nUA_DISPLAY_SRGB = "1"')
# o modo ponteiro tomava lstick/dpad/A/B e desenhava um cursor (30/11, RG43H): o mouse virtual fica só para
# Mouse.current não ser nulo (AllIn1SpriteShader lê sem checar); o pad inteiro vai para o jogo
rep(r'^UA_DISPLAY_SRGB = "1"$', 'UA_DISPLAY_SRGB = "1"\nUA_POINTER_MOVE = "none"\nUA_POINTER_BUTTONS = "none"\nUA_POINTER_CURSOR = "0"')
# 30 fps fixos (RG43H 30/11: a fase oscilava 25-37 fps); a cadência exata vem do vsyncpace.so (launcher)
rep(r'^UA_POINTER_CURSOR = "0"$', 'UA_POINTER_CURSOR = "0"\nUA_FRAME_RATE = "30"')
# imagem Low: 768x576 (a fase era GPU-bound a 1024x768) e as opções de desempenho do próprio jogo desligadas
# por padrão (luzes 2D do URP: 77 -> 42 passadas por quadro); o jogador pode religá-las no menu
rep(r'^\[runtime_low\]$', '[runtime_low]\nUA_RENDER_SIZE = "768x576"\nUA_PREFS_DEFAULTS = "performanceLights=0 performanceFog=0 performanceParticles=0"')
# patch do Assembly-CSharp no aparelho (avisos com pad genérico, varreduras periódicas, botões de
# resolução, câmera duplicada, névoa): patch/ivpatch, compilado linux-arm64 autocontido
rep(r'^assembly_patches = .*', 'assembly_patches = [{name = "Assembly-CSharp.dll", command = "{setup}/files/ivpatch {managed} {out}", files = []}]')
rep(r'^commands = \[.*\]', 'commands = ["patch/build.sh", "patch/vsyncpace/build.sh"]')
rep(r'^outputs = \{.*\}', 'outputs = {"setup/files/ivpatch" = "{build}/ivpatch", "vsyncpace.so" = "{build}/vsyncpace.so"}')
rep(r'^desc = ".*"', 'desc = "Infinitevania, a 2D action platformer, on Unity\'s Android player run natively on the handheld."')
rep(r'^inst = ".*"', 'inst = "Copy the Windows game folder (Steam) into ports/infinitevania/gamedata/, and for sound fmodstudioapi20204android.tar.gz (FMOD Engine 2.02.04 for Android, from fmod.com) beside it. The first launch builds the game (about an hour)."')
open(p, 'w').write(s)
EOF
diff port.toml.orig port.toml || true
find "$P" -maxdepth 1 -name '*.sh' ! -name package.sh -delete
cd ~/gk/ports && $PMU port new infinitevania --data "$G" > /tmp/iv-new2.txt 2>&1 || { tail -30 /tmp/iv-new2.txt; exit 1; }
# launcher: ua_host sem terminal e o vigia de Select+Start (como no Raider Kid)
L=$(ls "$P"/*.sh | grep -v '/package.sh$' | head -1)
echo "launcher: $L"
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
# cadência de 30 fps exatos: vsyncpace.so só no ua_host (VSYNCPACE=0 no port.env desliga)
grep -q vsyncpace "$L" || sed -i 's#^LD_LIBRARY_PATH=\(.*\./ua_host "\$GAMEDIR"\)#[ -f "$GAMEDIR/vsyncpace.so" ] \&\& [ "${VSYNCPACE:-1}" != 0 ] \&\& IV_PRELOAD="$GAMEDIR/vsyncpace.so"\nLD_PRELOAD=$IV_PRELOAD LD_LIBRARY_PATH=\1#' "$L"
grep -n -B1 'ua_host "$GAMEDIR"' "$L"
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: gptokeyb2 misses it on some handhelds; exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
grep -n -A2 'GPTOKEYB2 "ua_host"' "$L" || echo "AVISO: linha do gptokeyb2 nao achada"
grep -n 'ua_host "$GAMEDIR"' "$L" || echo "AVISO: linha do ua_host nao achada"
bash -n "$L"
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$IV/donors \
  PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'EOF'
import zipfile
z = zipfile.ZipFile('out/infinitevania.zip')
n = z.namelist()
print('testzip:', z.testzip())
for f in ('infinitevania/exitwatch.py', 'infinitevania/port.env', 'infinitevania/setup/hooks/post_install',
          'infinitevania/setup/files/ivpatch', 'infinitevania/vsyncpace.so'):
    print('ok' if f in n else 'FALTA', f)
print('launcher:', [x for x in n if x.endswith('.sh') and '/' not in x])
print('donor:', [x for x in n if 'donor' in x])
bad = [x for x in n if x.lower().endswith(('.assets', '.ress', '.resource', '.bank')) or 'fmod' in x.lower() and x.endswith('.so')
       or x.endswith(('Assembly-CSharp.dll', 'globalgamemanagers', 'steam_api64.dll'))]
print('arquivos do jogo/FMOD no zip (deve ser vazio):', bad)
EOF
grep -v '^#' port.env | grep -v '^$' | head -30
mkdir -p $IV/dist
cp out/infinitevania.zip $IV/dist/
ls -la $IV/dist/infinitevania.zip
