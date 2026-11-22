#!/bin/bash
set -eu
GAMEDIR=/roms/ports/gow-collection-vita
exec sudo -n systemd-run --collect --no-block --unit=gow-rg52 --property='ExecStopPost=/bin/systemctl start emulationstation' /bin/bash "$GAMEDIR/runtime/run-rg52.sh"
