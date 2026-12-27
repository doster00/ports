#!/bin/bash
# Uso: f2-play.sh CENARIO SAIDA [args extras do play.py]
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
export PYTHONPATH=.:build/recomp-deps TMPDIR=$W/build/tmp
SC=$1; OUT=$2; shift 2
mkdir -p build/runs logs
T0=$(date +%s)
python3 tools/play.py "$SC" "build/runs/$OUT" "$@" > "logs/play-$OUT.log" 2>&1
echo "rc=$? em $(( $(date +%s)-T0 )) s" >> "logs/play-$OUT.log"
tail -30 "logs/play-$OUT.log"
ls "build/runs/$OUT/frames" 2>/dev/null | tail -5
