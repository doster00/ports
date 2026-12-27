#!/bin/bash
# o-build.sh NOME [opções do tools/linux/build_game.py: --fast --pgo-train DIR --pgo-use DIR] — jogo linux-arm64
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
export PYTHONPATH=.:build/recomp-deps
N=$1; shift
SND=build/game-code/sound-dlls/linux
T0=$(date +%s)
python3 tools/linux/build_game.py build/linux/$N --sound "$SND" "$@" || { echo "JOGO FALHOU rc=$?"; exit 1; }
echo "jogo ok em $(( $(date +%s)-T0 )) s"
B=build/linux/$N/psychonauts.aarch64
ls -la $B; sha256sum $B
echo "GLIBC max: $(objdump -T "$B" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
