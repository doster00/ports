#!/bin/bash
# Correcao do R36S no launcher + pacote (WSL). Rodar depois de package.sh/port new.
set -eo pipefail
source ~/gk/venv/bin/activate
P=~/gk/ports/monstersanctuary; L="$P/Monster Sanctuary.sh"
# Unity can block reading the terminal on the R36S (seen with Moonlighter's 2019.2)
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
grep -qF './ua_host "$GAMEDIR" </dev/null' "$L"; bash -n "$L"
cd $P
PMUNITY=~/gk/portmaster-unity DONORS=/mnt/d/Projetos/ports/monster-sanctuary/donors PMU_DIR=~/gk/portmaster-unity/tools/port/out/pmu PYTHON=python bash ./package.sh 2>&1 | grep -E "^built|warning" || true
python - <<'PY'
from zipfile import ZipFile
with ZipFile('out/monstersanctuary.zip') as z:
    assert z.testzip() is None
    assert b'./ua_host "$GAMEDIR" </dev/null' in z.read('Monster Sanctuary.sh')
    bad = [n for n in z.namelist() if n.endswith(('Assembly-CSharp.dll', '.assets', '.resS', 'globalgamemanagers', '.obb'))]
    assert not bad, bad
print('zip verificado')
PY
cp out/monstersanctuary.zip /mnt/d/Projetos/ports/monster-sanctuary/
