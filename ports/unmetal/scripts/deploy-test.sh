#!/bin/bash
# Do Git Bash: compila no WSL, envia o binário ao R36S e roda o teste. Uso: deploy-test.sh [segundos] [AGG_ENV extra]
# Variável NOBUILD=1 pula a compilação.
set -e
H=${AGG_HOST:-ark@${CONSOLE_IP}}
cd /d/Projetos/ports/unmetal
[ -n "$NOBUILD" ] || MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-26.04 bash /mnt/d/Projetos/ports/unmetal/scripts/wsl/build.sh 2>&1 | grep -E '^ok|rror|âncora|warning: (implicit|incompatible)' || true
scp -q build/bin/unmetal-nx $H:/roms/ports/unmetal/bin/unmetal-nx.new
scp -q dist/test/inject.py $H:/roms/ports/unmetal/inject.py; scp -q dist/test/run-test.sh $H:/roms/ports/unmetal/run-test.sh.new; scp -q dist/test/port_clocks.py $H:/roms/ports/unmetal/port_clocks.py
ssh $H "cd /roms/ports/unmetal; mv bin/unmetal-nx.new bin/unmetal-nx; mv run-test.sh.new run-test.sh; chmod +x bin/unmetal-nx; AGG_ENV='${2:-}' AGG_INPUT='${AGG_INPUT:-}' AGG_VOL='${AGG_VOL:-}' AGG_SHOTS='${AGG_SHOTS:-}' AGG_PERF_AT='${AGG_PERF_AT:-}' AGG_PERF_G='${AGG_PERF_G:-}' CC_GLSHOT='${CC_GLSHOT:-}' GB_CLOCKS='${GB_CLOCKS:-}' GB_GPU_MHZ='${GB_GPU_MHZ:-}' GB_CPU_MAX_MHZ='${GB_CPU_MAX_MHZ:-}' bash run-test.sh ${1:-40} >/tmp/gb-test.out 2>&1; grep -v '^MAP \|^HOST_CPU\|^NXC6\|^\[t2/gptk\]\|ROMFS_READ\|^Vm\|^CC_GPA ' reports/run.log | tail -${TAILN:-40}; echo; cat reports/mem.log 2>/dev/null"
