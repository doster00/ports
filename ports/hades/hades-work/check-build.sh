#!/bin/bash
set -eu
echo '=== ACTIVITY ==='
ps -eo comm= | grep -E 'hdloader|gow|retroarch' || true
echo '=== BUILD FILES ==='
ls -l /roms/ports/hades-src/port/hades/hdloader /roms/ports/hades/hdloader
ls /roms/ports/hades-src/third_party/gmloader-next/build/aarch64-linux-gnu/thunks/libc/
echo '=== MAKE TARGET ==='
cat /roms/ports/hades-src/Makefile
echo '=== LIBC REQUIREMENTS ==='
readelf --version-info /roms/ports/hades/hdloader | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -4
