#!/bin/bash
set -eu
GAMEDIR=/roms/ports/gow-collection-vita
cd "$GAMEDIR"
if ps -eo comm= | grep -Eq '^(retroarch|gow-collection-|gow-g52-experim)'; then exit 1; fi
mkdir -p "$GAMEDIR/.runs/rg52"
exec > "$GAMEDIR/.runs/rg52/log.txt" 2>&1
echo 'RG52 experimental G52 family adaptation. Built-in G31 proof references are not G52 validation.'
echo 'Original port launcher and runtime preserved. See runtime/RG52-EXPERIMENTAL.md.'
restore_es() { systemctl start emulationstation; }
for controlfolder in /opt/system/Tools/PortMaster /opt/tools/PortMaster /roms/ports/PortMaster; do
  if [ -f "$controlfolder/control.txt" ]; then
    set +eu
    source "$controlfolder/control.txt"
    [ ! -f "$controlfolder/mod_${CFW_NAME:-}.txt" ] || source "$controlfolder/mod_${CFW_NAME}.txt"
    get_controls
    set -eu
    break
  fi
done
trap restore_es EXIT
systemctl stop emulationstation
chmod +x "$GAMEDIR/runtime/gow-g52-experimental"
set +e
"$GAMEDIR/runtime/gow-g52-experimental" --profile auto --app-dir "$GAMEDIR/data/gow/app" --save-dir "$GAMEDIR/save" --run-dir "$GAMEDIR/.runs/rg52" --shader-dir "$GAMEDIR/data/gow/shaders/runtime-v4-vector-v1-contracts" --executable eboot.bin --timeout 0
status=$?
set -e
echo "RG52_RUNTIME_EXIT=$status"
exit "$status"
