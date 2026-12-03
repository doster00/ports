#!/bin/bash
cd ~/gk/pmu-main
start=$(date +%s)
bash runtime/build.sh > ~/gk/dredge/runtime-build.log 2>&1
echo "runtime rc=$? $(( $(date +%s)-start ))s"; tail -5 ~/gk/dredge/runtime-build.log
ls -la runtime/host/out/arm64/ua_host
