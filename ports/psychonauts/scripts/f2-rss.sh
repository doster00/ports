#!/bin/bash
# pico de RSS do programa desktop x86-64 no cenário title (120 s)
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
B=$W/build/cache/manifest-validation/cpp-auto-1648-profile-f1ab77e6688843bfb88b35c6/native-O2
OUT=$W/build/runs/rss-1; mkdir -p $OUT; export PYTHONPATH=.:build/recomp-deps
UD=$(python3 -c "from tools.contracts.userdata_contract import new_namespace;print(new_namespace())")
cd $OUT
env PSYCHONAUTS_GAME_DIR=$W/game PSYCHONAUTS_GAME_ROOT=$W/game PSYCHONAUTS_USERDATA_ROOT=$UD PSYNX_PRESENT_LOG=100 \
  PSYCHONAUTS_WINDOW_HIDDEN=1 PSYCHONAUTS_HEADLESS=0 PSYNX_INPUT_SCRIPT=400:0x39:10 \
  /usr/bin/time -v timeout -s INT 120 "$B" < /dev/null > out.bin 2> stderr.txt
grep -E "Maximum resident|Elapsed" stderr.txt; grep "^present" stderr.txt | tail -1
