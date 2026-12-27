#!/bin/bash
# Lone Fungus: compila build/bin/lonefungus-nx no WSL (Zig). Pré-requisito: build/guest gerado por src/tools/prepare.py.
set -eo pipefail
cd /mnt/d/Projetos/ports/lonefungus
python3 -I src/tools/build.py 2>&1 | grep -v "^$" | tail -${TAILN:-60}
