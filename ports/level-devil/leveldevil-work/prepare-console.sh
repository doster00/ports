#!/bin/bash
set -eu
test "$(hostname)" = rg52mini
mkdir -p /roms/ports/leveldevil-study
echo '=== LIBRARIES ==='
/sbin/ldconfig -p | grep -E 'lib(EGL|GLES|X11|Xi|Xext|openal|Mali|mali|SDL2)'
df -h /roms
