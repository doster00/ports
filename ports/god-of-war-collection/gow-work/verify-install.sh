#!/bin/bash
cd /roms/ports/gow-collection-vita || exit
sha256sum runtime/gow-collection-vita-nextos runtime/gow-g52-experimental
bash -n runtime/run-rg52.sh
bash -n '/roms/ports/God of War RG52.sh'
echo '=== GAME EXECUTABLES ==='
find data/gow/app -maxdepth 3 -type f \( -name '*.bin' -o -name '*.self' \) -printf '%p\n' | head -20
echo '=== RECENT STATUS ==='
grep -E 'GXM_FATAL|RUNTIME_SIGNAL|APPLICATION_START|GOW_VITA_RUNTIME|executable=|guest=.*frames=' /tmp/gow-g52-test/log.txt | tail -8
systemctl is-active emulationstation
