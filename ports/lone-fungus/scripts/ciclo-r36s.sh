#!/bin/bash
# build -> troca o binário no R36S -> teste. Para se o build falhar ou se o hash no console não bater.
# Uso: LF_HOST=ark@IP bash scripts/ciclo-r36s.sh <tag> <segundos> [VAR=v ...]
cd "$(dirname "$0")/.."; B=build/bin/lonefungus-nx; rm -f $B
MSYS_NO_PATHCONV=1 TAILN=40 wsl bash -l /mnt/d/Projetos/ports/lonefungus/scripts/wsl/build.sh | grep -E "error|^ok|esperado"
[ -f $B ] || { echo "BUILD FALHOU"; exit 1; }
bash scripts/bin-r36s.sh > /tmp/lf-h; cat /tmp/lf-h; [ "$(sort -u /tmp/lf-h | wc -l)" = 1 ] || { echo "HASH DIFERENTE"; exit 1; }
bash scripts/teste-r36s.sh "$@"
