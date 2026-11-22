#!/bin/bash
set -eu
cd /roms/ports/gow-collection-vita
if ps -eo comm= | grep -Eq '^(retroarch|gow-collection-|gow-g52-experim)'; then echo 'Game running; refusing test'; exit 1; fi
test -f /tmp/gow-g52-experimental
mkdir -p /tmp/gow-g52-test
cleanup() { sudo -n systemctl start emulationstation; }
trap cleanup EXIT
sudo -n systemctl stop emulationstation
sleep 1
chmod +x /tmp/gow-g52-experimental
echo 'EXPERIMENTAL G52 FAMILY TEST: built-in G31 proof references are not G52 validation.' > /tmp/gow-g52-test/log.txt
set +e
sudo -n timeout -k 5 180 /tmp/gow-g52-experimental --profile auto --app-dir /roms/ports/gow-collection-vita/data/gow/app --save-dir /roms/ports/gow-collection-vita/save --run-dir /tmp/gow-g52-test --shader-dir /roms/ports/gow-collection-vita/data/gow/shaders/runtime-v4-vector-v1-contracts --executable eboot.bin --timeout 175 >> /tmp/gow-g52-test/log.txt 2>&1
result=$?
set -e
echo "TEST_EXIT=$result"
tail -45 /tmp/gow-g52-test/log.txt
