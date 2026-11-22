#!/bin/bash
set -eu
bash -n '/roms/ports/God of War RG52.sh'
bash -n /roms/ports/gow-collection-vita/runtime/run-rg52.sh
bash '/roms/ports/God of War RG52.sh'
sleep 7
sudo -n systemctl show gow-rg52 -p ActiveState -p ExecStopPost
sudo -n systemctl stop gow-rg52
sleep 2
systemctl is-active emulationstation
