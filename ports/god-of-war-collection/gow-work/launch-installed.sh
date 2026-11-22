#!/bin/bash
echo '=== PREVIOUS TEST END ==='
tail -7 /tmp/gow-g52-test/log.txt
echo '=== ACTIVE ==='
ps -eo comm= | grep -E 'gow|emulationstatio' || true
echo '=== LAUNCH INSTALLED ==='
bash '/roms/ports/God of War RG52.sh'
sleep 5
sudo -n systemctl status gow-rg52 --no-pager -l | head -18
tail -12 /roms/ports/gow-collection-vita/.runs/rg52/log.txt
