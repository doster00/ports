#!/bin/bash
# Build completo do dmhost Linux (gfx null): compila (probe-link) + liga com stubs (probe-relink).
set -e
bash /mnt/d/Projetos/ports/animal-well/scripts/wsl/probe-link.sh | grep -E "FALHA|falhas|aplicado"
bash /mnt/d/Projetos/ports/animal-well/scripts/wsl/probe-relink.sh | tail -4
sha256sum ~/sw/dmprobe2/dmhost
