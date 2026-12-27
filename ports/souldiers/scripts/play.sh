#!/bin/bash
# PC: play.sh <tag> "<VARS>" ...: partida nova com o cache/jitwarm do usuario (/roms/so-opt-ref) e ~90 s de jogo ativo; quadros em frames.txt (24/12/2026)
export MSYS_NO_PATHCONV=1 TESTDATA=${TESTDATA:-/roms/so-opt-ref}; F=/d/Projetos/ports/souldiers; W=D:/Projetos/ports/souldiers
P=; for k in 1 2 3; do P="$P press right 3; press a; press y; press y; press right 3; press a 0.5; press y; press x; sleep 1; press left 2; press a; press y; press l; sleep 1;"; done
while [ $# -gt 1 ]; do
  bash $F/scripts/run-test.sh 800 $1 "" "drive:until GUILayer_MainMenu.loaded b 3 260; until GUILayer_SelectCharacter.loaded b,start 2 420; sleep 4; until GUILayer_IngameConfig.loaded b 3 60; sleep 20; mark parado; shot; thr 20; mark joga;$P shot; mark fim; ${EXTRA:-}" "UA_FRAME_LOG=/tmp/so-frames.txt $2" > $F/build/$1.out 2>&1
  O=$F/captures/so-$1; echo "=== $1 [$2]"; tail -3 $O/inject.log
  python $W/scripts/playsum.py $W/captures/so-$1
  shift 2
done
