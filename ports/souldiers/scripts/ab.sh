#!/bin/bash
# PC: ab.sh <tag> "<VARS>" [<tag> "<VARS>" ...]: mesmo save e mesmo roteiro em cada teste. O save de referencia fica em /roms/so-save-ref (criado na 1.a vez)
export MSYS_NO_PATHCONV=1; F=/d/Projetos/ports/souldiers; R=/d/Projetos/ports/minishoot/scripts
while [ $# -gt 1 ]; do
  (cd $R; python r36s.py run 'set -e; cd /roms/ports/souldiers; ! pgrep -x ua_host; [ -d /roms/so-save-ref ] || cp -r data /roms/so-save-ref; rm -rf data; cp -r /roms/so-save-ref data; sync; du -sh data') || exit 1
  bash $F/scripts/run-test.sh 800 $1 "" "drive:until GUILayer_MainMenu.loaded b 3 260; until GUILayer_SelectCharacter.loaded b,start 2 420; sleep 4; until GUILayer_IngameConfig.loaded b 3 60; until GUILayer_HUD.loaded - 1 60; sleep 20; shot; dump fase; sleep 20; prof 10; shot; press right 4; shot; press y; shot; sleep 3; mark fim" "UA_PROF=500 SO_LOG=1 $2" > $F/build/$1.out 2>&1
  echo "=== $1 [$2]"; tail -3 $F/captures/so-$1/inject.log; grep "^\[fps\]" $F/captures/so-$1/log.txt | tail -6 | cut -c1-150; grep "\[soperf\]" $F/captures/so-$1/log.txt | grep -v "kept\|left alone" | tail -5
  shift 2
done
