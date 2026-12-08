#!/bin/bash
# Do Git Bash: compila no WSL, envia o binário ao R36S e roda o teste. Uso: deploy-test.sh [segundos] [AGG_ENV extra]
# Variável NOBUILD=1 pula a compilação.
set -e
H=${AGG_HOST:-ark@${CONSOLE_IP}}
cd /d/Projetos/ports/gunbrella
[ -n "$NOBUILD" ] || MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-26.04 bash /mnt/d/Projetos/ports/gunbrella/scripts/wsl/build.sh 2>&1 | grep -E '^ok|rror|âncora|warning: (implicit|incompatible)' || true
scp -q build/bin/gunbrella-nx $H:/roms/ports/gunbrella/bin/gunbrella-nx.new
scp -q dist/test/run-test.sh $H:/roms/ports/gunbrella/run-test.sh.new; scp -q dist/test/port_clocks.py $H:/roms/ports/gunbrella/port_clocks.py
ssh $H "cd /roms/ports/gunbrella; mv bin/gunbrella-nx.new bin/gunbrella-nx; mv run-test.sh.new run-test.sh; chmod +x bin/gunbrella-nx; AGG_ENV='${2:-}' AGG_INPUT='${AGG_INPUT:-}' AGG_SHOTS='${AGG_SHOTS:-}' AGG_PERF_AT='${AGG_PERF_AT:-}' AGG_PERF_G='${AGG_PERF_G:-}' CC_GLSHOT='${CC_GLSHOT:-}' GB_CLOCKS='${GB_CLOCKS:-}' GB_GPU_MHZ='${GB_GPU_MHZ:-}' GB_CPU_MAX_MHZ='${GB_CPU_MAX_MHZ:-}' bash run-test.sh ${1:-40} >/tmp/gb-test.out 2>&1; grep -v '^MAP \|^HOST_CPU\|^NXC6\|^\[t2/gptk\]\|ROMFS_READ\|^Vm\|^CC_GPA ' reports/run.log | tail -${TAILN:-40}; echo; cat reports/mem.log 2>/dev/null"
