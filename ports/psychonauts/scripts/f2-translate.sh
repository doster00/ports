#!/bin/bash
# Fase 2: traducao do jogo inteiro (native + aarch64, O2)
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
mkdir -p build/fixtures/phase25 build/tmp logs
[ -f build/fixtures/phase25/windows-game-find.json ] || cp ~/AppData/Local/Temp/claude/s/657425740336/scratchpad/windows-game-find.json build/fixtures/phase25/
sha256sum build/fixtures/phase25/windows-game-find.json
export PYTHONPATH=.:build/recomp-deps TMPDIR=$W/build/tmp
T0=$(date +%s)
python3 tools/pipeline/regenerate_game.py --live-calls --output build/game-code/whole-game-program --targets ${TARGETS:-native aarch64} --optimizations ${OPTS:-O2} > logs/regen.log 2>&1
RC=$?
echo "regen rc=$RC em $(( $(date +%s)-T0 )) s" | tee -a logs/regen.log
tail -20 logs/regen.log
du -sh build/game-code/whole-game-program
