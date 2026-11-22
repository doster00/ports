#!/bin/bash
# Regenera e empacota o port do Moonlighter (rodar no WSL: tr -d '\r' < package.sh > /tmp/x.sh && bash /tmp/x.sh)
set -eo pipefail
source ~/gk/venv/bin/activate
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
ML=/mnt/d/Projetos/ports/moonlighter
P=~/gk/ports/moonlighter
# ganchos do setup (fonte: D:\Projetos\ports\moonlighter\hooks), sem CRLF
mkdir -p $P/hooks
for h in pre_convert post_install; do tr -d '\r' < $ML/hooks/$h.sh > $P/hooks/$h.sh; done
tr -d '\r' < $ML/exitwatch.py > $P/exitwatch.py
cd $P
grep -q '^extra = \[\]' port.toml && sed -i 's#^extra = \[\]#extra = ["exitwatch.py"]#' port.toml
sed -i 's/^asmpatch = "off"/asmpatch = "auto"/' port.toml
grep -q '^hooks = {}' port.toml && sed -i 's#^hooks = {}#hooks = {pre_convert = "hooks/pre_convert.sh", post_install = "hooks/post_install.sh"}#' port.toml
grep -n -E '^(asmpatch|hooks|UA_ASPECT)' port.toml
# regenera a pasta do port a partir do port.toml
cd ~/gk/ports && PYTHONPATH=~/gk/portmaster-unity/convert python -m pmunity port new moonlighter --data $ML/gog/Moonlighter > /tmp/ml-new2.txt 2>&1 || { tail -30 /tmp/ml-new2.txt; exit 1; }
# Select+Start: o ini gerado tem [controls] vazio, que desliga a camada de atalho do gptokeyb2
tr -d '\r' < $ML/moonlighter.ini > $P/moonlighter/moonlighter.ini
# ... e nem com o ini próprio o gptokeyb2 pega o combo no RG43H: o vigia exitwatch.py lê o evdev direto
L=$P/Moonlighter.sh
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: gptokeyb2 misses it on the RK3562 handhelds; exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
# Unity 2019.2 can block reading the terminal on the R36S.
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
# Reapply device defaults on upgrades while preserving the player's options and converted game.
U="$P/moonlighter/setup/update"
sed -i '/^# the setup folder goes/i [ ! -f "$S/hooks/post_install.sh" ] || . "$S/hooks/post_install.sh" || fail "Could not apply Moonlighter display defaults."\n' "$U"
grep -qF './ua_host "$GAMEDIR" </dev/null' "$L"
grep -qF '. "$S/hooks/post_install.sh"' "$U"
bash -n "$L"
bash -n "$U"
grep -n -A2 'GPTOKEYB2 "ua_host"' "$L"
ls $P/moonlighter/setup/hooks $P/moonlighter/exitwatch.py
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=$ML/donors \
  PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -v -E '^  - ' | tail -12
python - <<'EOF'
from zipfile import ZipFile

with ZipFile('out/moonlighter.zip') as archive:
    assert archive.testzip() is None
    assert b'hk_hotkey' in archive.read('moonlighter/moonlighter.ini')
    assert b'UA_ASPECT' in archive.read('moonlighter/port.env')
    assert b'rockchip,rk3326' in archive.read('moonlighter/setup/hooks/post_install.sh')
    assert b'1536' in archive.read('moonlighter/setup/hooks/pre_convert.sh')
    assert b'. "$S/hooks/post_install.sh"' in archive.read('moonlighter/setup/update')
    assert b'./ua_host "$GAMEDIR" </dev/null' in archive.read('Moonlighter.sh')
    assert b'!= b"ua_host"' in archive.read('moonlighter/exitwatch.py')
    assert 'moonlighter/Moonlighter.apk' not in archive.namelist()
    assert not any(name.endswith(('.obb', 'Assembly-CSharp.dll')) for name in archive.namelist())
print('Moonlighter ZIP verified')
EOF
cp out/moonlighter.zip $ML/
