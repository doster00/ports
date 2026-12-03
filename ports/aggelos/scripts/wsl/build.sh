#!/bin/bash
# Aggelos: compila build/bin/aggelos-nx no WSL (Zig). Pré-requisito: build/guest gerado por src/tools/prepare.py.
set -e
cd /mnt/d/Projetos/ports/aggelos
python3 -I src/tools/build.py 2>&1 | grep -v "^$" | tail -${TAILN:-60}
