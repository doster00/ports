#!/bin/bash
# Gera e empacota o port do Tails of Iron (GOG PC, Unity 2020.3.7f1 Mono) pela rota android do pmunity.
# Antes, no Git Bash: bash /d/Projetos/ports/tailsofiron/xinputstub/build.sh   (stubs armv7 -> stubs/)
# WSL: tr -d '\r' < /mnt/d/Projetos/ports/tailsofiron/package.sh > /tmp/ti.sh && bash /tmp/ti.sh
set -e
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH" DOTNET_ROOT="$HOME/.dotnet"
TI=/mnt/d/Projetos/ports/tailsofiron
G=$TI/gamedata-src
PMU=~/gk/portmaster-unity/tools/port/out/pmu/pmu
P=~/gk/ports/tailsofiron
mkdir -p ~/gk/ports
if [ ! -f $P/port.toml ]; then
  cd ~/gk/ports && $PMU port new tailsofiron --data "$G" > $TI/experiments/port-new.txt 2>&1 || { tail -30 $TI/experiments/port-new.txt; exit 1; }
fi
mkdir -p $P/hooks $P/stubs
tr -d '\r' < $TI/hooks/post_install.sh > $P/hooks/post_install.sh
tr -d '\r' < $TI/exitwatch.py > $P/exitwatch.py
tr -d '\r' < $TI/port_clocks.py > $P/port_clocks.py
tr -d '\r' < $TI/tools/bundleunpack.py > $P/bundleunpack.py
tr -d '\r' < $TI/tools/urptweak.py > $P/urptweak.py
for f in libXInputInterface.so libhid.so libsetupapi.so; do cp $TI/stubs/$f $P/stubs/$f; done
cd $P
[ -f port.toml.orig ] || cp port.toml port.toml.orig
python3 - <<'PY'
import re
p='port.toml'; s=open(p).read()
def rep(pat,new):
    global s
    if re.search('^'+re.escape(new)+'$',s,flags=re.M): return
    if not re.search(pat,s,flags=re.M): raise SystemExit('nao achei: '+pat)
    s=re.sub(pat,new,s,count=1,flags=re.M)
rep(r'^porter = \[.*\]','porter = ["doster00"]')
rep(r'^asmpatch = ".*"','asmpatch = "auto"')
# saves em Application.dataPath/Resources/SaveFiles: no Android dataPath é o OBB -> Game_Data/ ao lado do APK
rep(r'^data_path = .*','data_path = true')
rep(r'^hooks = .*','hooks = {post_install = "hooks/post_install.sh"}')
rep(r'^extra = .*','extra = ["exitwatch.py", "port_clocks.py", "bundleunpack.py", "urptweak.py", "stubs/libXInputInterface.so", "stubs/libhid.so", "stubs/libsetupapi.so"]')
# 1 GB: 3,6 GB de DXT5 nos bundles; com ASTC 4x4 em escala 1 o carregamento do 1º nível esgota RAM+zram no R36S
# escala 0,5 + 4x4: GPU (Mali) 120 MB no menu -> 360 MB carregando o 1º nível, OOM aos 243 s; 6x6 = 3,56 bpp (-55 %)
if '[convert.textures]' not in s:
    s = s.replace('[convert.shaders]', '[convert.textures]\nlowmem_scale = 0.5\nlowmem_block = [6, 6]\n\n[convert.shaders]', 1)
elif 'lowmem_block' not in s:
    s = s.replace('lowmem_scale = 0.5\n', 'lowmem_scale = 0.5\nlowmem_block = [6, 6]\n', 1)
open(p,'w').write(s)
PY
diff port.toml.orig port.toml || true
# regenera a pasta do port a partir do port.toml (sem isso o zip sai sem os hooks)
find "$P" -maxdepth 1 -name '*.sh' ! -name package.sh -delete
cd ~/gk/ports && $PMU port new tailsofiron --data "$G" > $TI/experiments/port-new2.txt 2>&1 || { tail -30 $TI/experiments/port-new2.txt; exit 1; }
cd $P
L="$P/Tails of Iron.sh"
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a command -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
python3 $TI/launcher-patch.py "$L"
grep -n 'exitwatch\|ua_host "$GAMEDIR"\|TI_DETACHED=1\|ti_restore$' "$L"; bash -n "$L"
PMUNITY=~/gk/portmaster-unity DONORS=$TI/donors PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python \
  bash ./package.sh > $TI/experiments/port-package.txt 2>&1 || { tail -30 $TI/experiments/port-package.txt; exit 1; }
grep -v -E '^  - ' $TI/experiments/port-package.txt | tail -6
python3 - <<'PY'
import zipfile
z = zipfile.ZipFile('out/tailsofiron.zip'); n = z.namelist(); print('testzip:', z.testzip())
for f in ('tailsofiron/setup/hooks/post_install', 'tailsofiron/exitwatch.py', 'tailsofiron/port_clocks.py',
          'tailsofiron/bundleunpack.py', 'tailsofiron/urptweak.py', 'tailsofiron/libXInputInterface.so',
          'tailsofiron/libhid.so', 'tailsofiron/libsetupapi.so'):
    print('ok' if f in n else 'FALTA', f)
bad = [x for x in n if x.lower().endswith(('.assets', '.ress', '.bank', 'assembly-csharp.dll', 'globalgamemanagers')) or 'libfmod' in x.lower()]
print('arquivos do jogo/FMOD no zip (deve ser vazio):', bad)
import re; print([l for l in z.read('tailsofiron/setup/convert.json').decode().split(',') if 'scale' in l])
PY
cp out/tailsofiron.zip $TI/
