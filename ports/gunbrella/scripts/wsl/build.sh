#!/bin/bash
# Gunbrella: compila build/bin/cryptcustodian-nx no WSL (Zig). Pré-requisito: build/guest gerado por prepare.py.
set -e
cd /mnt/d/Projetos/ports/gunbrella
python3 -I src/tools/build.py 2>&1 | grep -v "^$" | tail -${TAILN:-60}
