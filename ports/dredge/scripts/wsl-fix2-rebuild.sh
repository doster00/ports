#!/bin/bash
cd ~/gk/pmu-main/runtime/jni
[ -f fakejni.c.orig ] || cp fakejni.c fakejni.c.orig
python3 -I /mnt/d/Projetos/ports/dredge/scripts/fix-dots.py fakejni.c || exit 1
cd ~/gk/pmu-main; git diff --stat
start=$(date +%s)
ARCH=arm64 bash runtime/jni/build.sh all > ~/gk/dredge/rebuild2.log 2>&1 && ARCH=arm64 bash runtime/host/build.sh >> ~/gk/dredge/rebuild2.log 2>&1
echo "rebuild rc=$? $(( $(date +%s)-start ))s"; grep -n -E "error:" ~/gk/dredge/rebuild2.log | head -5
sha256sum runtime/host/out/arm64/ua_host
cp runtime/host/out/arm64/ua_host /mnt/d/Projetos/ports/dredge/build/ua_host64-fix2
cp runtime/host/out/arm64/ua_host.debug /mnt/d/Projetos/ports/dredge/build/ua_host64-fix2.debug
