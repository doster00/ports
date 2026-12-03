#!/bin/bash
cd ~/gk/pmu-main/runtime/jni
[ -f up_services.c.orig ] || cp up_services.c up_services.c.orig
python3 -I /mnt/d/Projetos/ports/dredge/scripts/fix3-pgok.py up_services.c || exit 1
cd ~/gk/pmu-main; git diff --stat
ls runtime/jni/test | head; grep -n "test" runtime/jni/build.sh | head -5
sed -n 475,500p runtime/jni/test/test_unityplayer.c
start=$(date +%s)
ARCH=arm64 bash runtime/jni/build.sh all > ~/gk/dredge/rebuild3.log 2>&1 && ARCH=arm64 bash runtime/host/build.sh >> ~/gk/dredge/rebuild3.log 2>&1
echo "rebuild rc=$? $(( $(date +%s)-start ))s"; grep -n -E "error:|warning:.*up_services" ~/gk/dredge/rebuild3.log | head -10
sha256sum runtime/host/out/arm64/ua_host
cp runtime/host/out/arm64/ua_host /mnt/d/Projetos/ports/dredge/build/ua_host64-fix3
cp runtime/host/out/arm64/ua_host.debug /mnt/d/Projetos/ports/dredge/build/ua_host64-fix3.debug
