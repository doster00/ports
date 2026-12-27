#!/bin/bash
# PC: mem-test.sh <tag> "<VARS>": mesmo save de ab.sh; na fase: censo do heap (coleta completa), smaps/gpu, caminhada longa
# (troca de sala), segundo censo. Mede travadas, coletas e memoria (22/12/2026, licoes do Apotheon).
export MSYS_NO_PATHCONV=1 R36S_HOST=${R36S_HOST:-IP-DO-CONSOLE}; F=/d/Projetos/ports/souldiers; R=/d/Projetos/ports/minishoot/scripts
(cd $R; python r36s.py run 'set -e; cd /roms/ports/souldiers; ! pgrep -x ua_host; rm -rf data; cp -r /roms/so-save-ref data; sync') || exit 1
bash $F/scripts/run-test.sh 900 $1 "" "drive:until GUILayer_MainMenu.loaded b 3 260; until GUILayer_SelectCharacter.loaded b,start 2 420; sleep 4; until GUILayer_IngameConfig.loaded b 3 60; until GUILayer_HUD.loaded - 1 60; sleep 20; shot; mark gc1; gccensus; dump fase; sleep 20; mark anda; press right 25; shot; sleep 15; press left 25; shot; sleep 15; mark gc2; gccensus; dump fim; sleep 5; mark mapa; press select; sleep 5; shot; sleep 3; shot; press b; sleep 3; shot; mark fim" "UA_PROF=0 SO_LOG=1 UA_FRAME_LOCK=0 UA_GC_CENSUS=0 $2" > $F/build/$1.out 2>&1
O=$F/captures/so-$1; echo "=== $1 [$2]"; tail -14 $O/inject.log
grep -a "^\[fps\]" $O/log.txt | tail -40 | cut -c1-175
grep -a "^\[host\] gc\|^\[census\]" $O/log.txt | head -60 | cut -c1-200
tail -12 $O/mem.txt
