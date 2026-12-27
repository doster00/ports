#!/bin/bash
# f3-a64-run.sh SAIDA SEGUNDOS [O2|O0] — roda o binário aarch64 (GPU) sob qemu-aarch64, cenário "title"
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
S=${A64_SYSROOT:-$HOME/work/sysroot-trixie-arm64-psy}
B=$W/build/cache/manifest-validation/cpp-auto-1648-profile-f1ab77e6688843bfb88b35c6/native-aarch64-${3:-O2}
OUT=$W/build/runs/$1; SECS=$2
mkdir -p "$OUT/frames"
file "$B" | cut -c1-300; ls -la "$B"
echo "GLIBC max: $(objdump -T "$B" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)  GLIBCXX max: $(objdump -T "$B" | grep -o 'GLIBCXX_[0-9.]*' | sort -uV | tail -1)"
readelf -d "$B" | grep NEEDED
export PYTHONPATH=.:build/recomp-deps
UD=$(python3 -c "from tools.contracts.userdata_contract import new_namespace;print(new_namespace())")
echo "$UD" > "$OUT/userdata-root.txt"
cd "$OUT"
T0=$(date +%s)
env QEMU_LD_PREFIX=$S LD_LIBRARY_PATH=$S/usr/lib/aarch64-linux-gnu:$S/lib/aarch64-linux-gnu \
  LIBGL_ALWAYS_SOFTWARE=1 \
  PSYCHONAUTS_GAME_DIR=$W/game PSYCHONAUTS_GAME_ROOT=$W/game PSYCHONAUTS_USERDATA_ROOT=$UD \
  PSYNX_PRESENT_LOG=100 PSYCHONAUTS_WINDOW_HIDDEN=1 PSYCHONAUTS_HEADLESS=0 \
  PSYNX_INPUT_SCRIPT=400:0x39:10 PSYNX_FRAME_DIR=$OUT/frames PSYNX_FRAME_LIMIT=0 PSYNX_FRAME_EVERY=${FRAME_EVERY:-50} \
  timeout $SECS qemu-aarch64 "$B" < /dev/null > out.bin 2> stderr.txt
echo "rc=$? em $(( $(date +%s)-T0 )) s"
grep -v "^  host" stderr.txt | tail -15
ls frames | tail -3
