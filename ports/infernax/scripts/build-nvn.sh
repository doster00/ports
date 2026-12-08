#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
work="$port/build/nvn"
repo=~/sw/droidplay-core
test -f "$work/patched/main.fixups.tsv"
test -f "$work/spv-sha256.txt"
mkdir -p "$port/build/bin"
python3 - "$work" <<'PY'
from pathlib import Path
import sys

work = Path(sys.argv[1])
recipe = Path("/mnt/d/Projetos/ports/absolum/scripts/build-nvn.sh").read_text()
replacements = (
    ("/mnt/d/Projetos/ports/absolum/profiles", str(work / "profiles"), 1),
    ("0100A83022A22000", "010039A016792000", 4),
    ("OUT=~/sw/abs-vk", "OUT=~/sw/infernax-vk", 1),
    ("/mnt/d/Projetos/ports/absolum/build/bin/absolum-nvn",
     str(work.parent.parent / "build" / "bin" / "infernax-nvn"), 1),
)
for old, new, count in replacements:
    if recipe.count(old) != count:
        raise SystemExit(f"Esperadas {count} ocorrências de {old!r}")
    recipe = recipe.replace(old, new)
start = recipe.index("# The FNA3D title")
end = recipe.index("\nPY\n", start) + len("\nPY\n")
recipe = recipe[:start] + 'cp "$DL/front_linux.c" "$OUT/gen/front_linux.c"\n' + recipe[end:]
(work / "run-build-nvn.sh").write_text(recipe, encoding="utf-8")
PY
cd "$repo"
bash "$work/run-build-nvn.sh" > "$work/host-build.log" 2>&1
tail -n 30 "$work/host-build.log"
