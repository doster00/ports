#!/bin/bash
cd ~/gk/pmu-main/runtime/loader
[ -f so_loader.c.orig ] || cp so_loader.c so_loader.c.orig
python3 -I /mnt/d/Projetos/ports/dredge/scripts/fix-bss.py so_loader.c || exit 1
git -C ~/gk/pmu-main diff --stat
cd ~/gk/pmu-main
start=$(date +%s)
ARCH=arm64 bash runtime/loader/build.sh > ~/gk/dredge/rebuild.log 2>&1 && ARCH=arm64 bash runtime/host/build.sh >> ~/gk/dredge/rebuild.log 2>&1
echo "rebuild rc=$? $(( $(date +%s)-start ))s"; tail -3 ~/gk/dredge/rebuild.log
ls -la runtime/host/out/arm64/ua_host; sha256sum runtime/host/out/arm64/ua_host
