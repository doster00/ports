#!/bin/bash
set -eu
cd /roms/ports/hades-src
if ps -eo comm= | grep -Eq '^(hdloader|retroarch|gow-g52-experim)$'; then echo 'Game running; refusing install'; exit 1; fi
cmp src/libc_extra.cpp /tmp/hades-libc-base.cpp
test ! -e src/libc_extra.cpp.before-sysconf
test ! -e /roms/ports/hades/hdloader.before-sysconf
cp -p src/libc_extra.cpp src/libc_extra.cpp.before-sysconf
cp -p /roms/ports/hades/hdloader /roms/ports/hades/hdloader.before-sysconf
cp /tmp/libc_extra.cpp src/libc_extra.cpp
cp /tmp/sysconf_compat.h src/sysconf_compat.h
g++ -Wall -Wextra -Werror /tmp/check-sysconf.cpp -o /tmp/hades-check-sysconf
/tmp/hades-check-sysconf
make -j2 > /tmp/hades-sysconf-build.log 2>&1 || { tail -65 /tmp/hades-sysconf-build.log; exit 1; }
echo '=== GLIBC ==='
readelf --version-info port/hades/hdloader | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -4
echo 'Private RG52 test build; not a portable PortMaster release.'
cp port/hades/hdloader /roms/ports/hades/hdloader.sysconf-new
chmod +x /roms/ports/hades/hdloader.sysconf-new
mv /roms/ports/hades/hdloader.sysconf-new /roms/ports/hades/hdloader
sha256sum /roms/ports/hades/hdloader /roms/ports/hades/hdloader.before-sysconf
