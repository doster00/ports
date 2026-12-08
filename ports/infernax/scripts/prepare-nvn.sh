#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
dump=${DOWNLOADS:-/mnt/c/Downloads}/inf_out
repo=~/sw/droidplay-core
work="$port/build/nvn"
game=010039A016792000
export DM_GAME="$game" DM_GAMES_DIR="$work/profiles" DM_TARGET=android
py=~/sw/venv-dm/bin/python
mkdir -p "$work/patched"
cd "$repo"
profile="$DM_GAMES_DIR/$game"
if ! grep -q $'^modules\t' "$profile/game.tsv" 2>/dev/null; then
    rm -f "$profile/game.tsv"
    "$py" - "$dump" "$profile" "$game" <<'PY'
from pathlib import Path
import sys

sys.path[:0] = ["scripts", "dm/games", "dm/tools"]
import profile_guess
import build_ipa_from_nsp as build

dump = Path(sys.argv[1])
build.pg = profile_guess
facts = profile_guess.facts_of(dump / "exefs", dump / "romfs")
profile = Path(sys.argv[2])
build.write_profile(profile, int(sys.argv[3], 16), {
    "F": facts,
    "name": "Infernax",
    "version": "v327680",
    "display": "v327680",
    "survey": str(dump),
})
PY
fi
if ! grep -q $'^shader_groups\t' "$profile/game.tsv"; then
    printf 'shader_groups\t/=romfs\nshader_note\tSwitch v327680\n' >> "$profile/game.tsv"
fi
for module in main subsdk0 sdk; do
    if ! "$py" dm/tools/patch_nso.py \
        "$dump/exefs/$module" "$work/patched" "$module" \
        > "$work/patched/$module.log" 2>&1; then
        tail -n 30 "$work/patched/$module.log"
        exit 1
    fi
    tail -n 2 "$work/patched/$module.log"
done
