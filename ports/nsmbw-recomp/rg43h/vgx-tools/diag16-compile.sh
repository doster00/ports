#!/bin/bash
set -eu
cd ~/nsmbw/build-a64-pgouse-fpg
[ -f WiiCompiled.before-diag16 ] || cp -p WiiCompiled WiiCompiled.before-diag16
md5sum WiiCompiled.before-diag16
nice -n 10 ninja -j3 WiiCompiled > /tmp/diag16-build.log 2>&1 || { tail -40 /tmp/diag16-build.log; exit 1; }
tail -5 /tmp/diag16-build.log
md5sum WiiCompiled
