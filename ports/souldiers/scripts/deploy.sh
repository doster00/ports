#!/bin/bash
# PC: envia build/inst.tar (port já convertido no PC) ao R36S, mantendo saves (data/) e o launcher
export MSYS_NO_PATHCONV=1; cd /d/Projetos/ports/minishoot/scripts
python r36s.py put D:/Projetos/ports/souldiers/build/inst.tar /roms/so-inst.tar && python r36s.py run 'set -e; pgrep ua_host && exit 1; cd /roms/ports/souldiers; rm -rf Game_Data Souldiers.apk; tar xf /roms/so-inst.tar -C /roms/ports --no-same-owner --no-same-permissions; rm /roms/so-inst.tar; sync; ls Game_Data/StreamingAssets/aa/StandaloneWindows64 | wc -l; du -sh Game_Data; cat port.env; amixer -q sset Playback 0%; amixer sget Playback | tail -1'
