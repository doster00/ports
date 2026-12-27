#!/bin/bash
# Minishoot' Adventures (Switch 1.0.6 = v393216): perfil DroidPlay (profile_guess) + patch_nso dos módulos. Base: Infernax/Chained Echoes.
set -euo pipefail
port=/mnt/d/Projetos/ports/minishootadventure
dump=$port/gamedata/v393216
game=010039F01FF3A000
export DM_GAMES_DIR="$port/profiles" DM_GAME=$game DM_TARGET=android
py=~/sw/venv-dm/bin/python
cd ~/sw/droidplay-core
profile="$DM_GAMES_DIR/$game"; mkdir -p "$profile"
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
facts = profile_guess.facts_of(dump / "ExeFS", dump / "RomFS")
build.write_profile(Path(sys.argv[2]), int(sys.argv[3], 16), {"F": facts, "name": "Minishoot' Adventures",
    "version": "v393216", "display": "1.0.6", "survey": str(dump)})
PY
fi
grep -q $'^shader_groups\t' "$profile/game.tsv" || printf 'shader_groups\t/Data/=data\nshader_note\tMinishoot Switch 1.0.6\n' >> "$profile/game.tsv"
cat "$profile/game.tsv"
out="$port/build/nvn/patched"; mkdir -p "$out"
[[ $# -gt 0 ]] || set -- main subsdk0 sdk
for module in "$@"; do
  if ! "$py" dm/tools/patch_nso.py "$dump/ExeFS/$module" "$out" "$module" > "$out/$module.log" 2>&1; then tail -n 25 "$out/$module.log"; exit 1; fi
  tail -n 2 "$out/$module.log"
done
