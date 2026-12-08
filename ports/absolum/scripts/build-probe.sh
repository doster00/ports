#!/bin/bash
set -euo pipefail
cd /mnt/d/Projetos/ports/absolum
ref=../crypt-custodian/src/tools
src=${DOWNLOADS:-/mnt/c/Downloads}/abs_out
export PYTHONPATH="$PWD/$ref"
image=build/guest/romfs.section
if [[ ! -f "$image" ]]; then
    python3 "$ref/mkromfs.py" "$src/romfs" "$image.partial"
    mv "$image.partial" "$image"
fi
python3 scripts/build-probe.py "$src/exefs" "$image" build/guest
