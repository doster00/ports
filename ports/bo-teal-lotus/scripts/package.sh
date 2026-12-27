#!/usr/bin/env bash
set -euo pipefail
dest=/mnt/d/Projetos/ports/bo-teal-lotus
work="$HOME/gk/bo-teal-lotus"
repo="$HOME/gk/pmu-armhf"
pmu="$HOME/gk/target-pmu-lastarmhf/release/pmu"
helpers="$HOME/gk/ports/infinitevania/out/zip/infinitevania"
mkdir -p "$work/tools"
cp "$helpers/setup/pmhlslcc" "$work/tools/pmhlslcc"
cp "$helpers/licenses/LICENSE.pmhlslcc-HLSLcc.txt" "$work/tools/pmhlslcc.LICENSE.txt"
export PMUNITY_REPO="$repo" PMUNITY="$repo"
export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$HOME/.cargo/bin:$PATH"
export DOTNET_ROOT="$HOME/.dotnet"
mkdir -p "$dest/dist"
"$pmu" port package "$work/boteallotus" --out "$work/package" --donors "$dest/donors" \
    --ua-host "$repo/runtime/host/out/ua_host" --pmu "$repo/tools/port/out/pmu" \
    --asmpatch-bin "$helpers/setup/asmpatch" --pmhlslcc-bin "$work/tools/pmhlslcc" --no-build
cp "$work/package/boteallotus.zip" "$dest/dist/"
python3 "$dest/scripts/patch-hotkey.py" "$dest/dist/boteallotus.zip" \
    /mnt/d/Projetos/claude/tools/device/exitwatch.py "$dest/dist/boteallotus-start-select.zip"
python3 - "$dest/dist/boteallotus.zip" <<'PY'
import re
import sys
from zipfile import ZipFile

with ZipFile(sys.argv[1]) as archive:
    corrupt = archive.testzip()
    if corrupt:
        sys.exit(f"Arquivo com erro de CRC: {corrupt}")
    names = archive.namelist()
    titles = [name for name in names if name.endswith(".sh") and "/" not in name]
    if len(titles) != 1:
        sys.exit(f"Esperava um launcher: {titles}")
    game_content = re.compile(
        r"/(?:Bo_Data/|gamedata/.+|globalgamemanagers$)|"
        r"\.(?:assets|ress|resource|bank|obb|dll|exe)$", re.IGNORECASE
    )
    unexpected = [name for name in names if game_content.search(name) and name != "boteallotus/gamedata/PUT_GAME_FILES_HERE.txt"]
    if unexpected:
        sys.exit(f"Conteúdo do jogo no pacote: {unexpected}")
    for name in ("boteallotus/ua_host", "boteallotus/setup/pmu"):
        if name not in names:
            sys.exit(f"Arquivo obrigatório ausente: {name}")
    if not any(name.endswith("/donor-2022.3.0f1-mono-armv7.apk") for name in names):
        sys.exit("Doador exato ausente")
    print("ZIP íntegro, launcher e doador presentes, dados do jogo ausentes.")
PY
sha256sum "$dest/dist/boteallotus.zip"
