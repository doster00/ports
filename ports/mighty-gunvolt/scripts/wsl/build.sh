#!/bin/bash
# Compila build/bin/mgv-nx no WSL (Zig). Antes: scripts/wsl/A-guest.sh.
cd /mnt/d/Projetos/ports/mightygunvolt-nx && python3 -I src/mgv-nx/build-local.py 2>&1 | grep -E -A3 "error|undefined|^exit|^ok:|^fontes|fora" | head -${TAILN:-60}
