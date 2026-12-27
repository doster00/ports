#!/bin/bash
# No aparelho: roda o setup do port sem o patcher (sem tela). ES pode ficar aberto.
for c in /opt/system/Tools/PortMaster /opt/tools/PortMaster $HOME/.local/share/PortMaster /roms/ports/PortMaster; do [ -f $c/control.txt ] && controlfolder=$c && break; done
export controlfolder DEVICE_ARCH=aarch64 GAMEDIR=/roms/ports/foxnforests
chmod +x $GAMEDIR/setup/patchscript
s=$(date +%s); timeout 1500 bash $GAMEDIR/setup/patchscript; echo "rc=$? em $(( $(date +%s)-s )) s; controlfolder=$controlfolder"
ls -la $GAMEDIR $GAMEDIR/Game_Data 2>/dev/null; free -m | head -3
