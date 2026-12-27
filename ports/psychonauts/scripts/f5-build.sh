#!/bin/bash
# f5-build.sh NOME — DLLs de som linux-arm64 + jogo inteiro linux-arm64 (build_game.py)
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
export PYTHONPATH=.:build/recomp-deps
N=${1:-v1}
SND=build/game-code/sound-dlls/linux
T0=$(date +%s)
if [ ! -d "$SND/objects" ] || [ -z "$(ls $SND/objects/*linux-arm64-O2* 2>/dev/null | head -1)" ]; then
  rm -rf "$SND"
  echo "== som $(date)"
  python3 tools/sound/build_dlls.py "$SND" --targets linux-arm64 --optimizations O2 || { echo "SOM FALHOU rc=$?"; exit 1; }
fi
echo "som ok em $(( $(date +%s)-T0 )) s"; ls "$SND"; ls "$SND/objects" | head
echo "== jogo $(date)"
python3 tools/linux/build_game.py build/linux/$N --sound "$SND" || { echo "JOGO FALHOU rc=$?"; exit 1; }
echo "jogo ok em $(( $(date +%s)-T0 )) s"
B=build/linux/$N/psychonauts.aarch64
file $B; ls -la $B; sha256sum $B
echo "GLIBC max: $(objdump -T "$B" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)  GLIBCXX max: $(objdump -T "$B" | grep -o 'GLIBCXX_[0-9.]*' | sort -uV | tail -1)"
aarch64-linux-gnu-readelf -d $B | grep -E 'NEEDED|RUNPATH|RPATH'
