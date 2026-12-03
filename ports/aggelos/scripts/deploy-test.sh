#!/bin/bash
# Do Git Bash: compila no WSL, envia o binário ao RG43H e roda o teste. Uso: deploy-test.sh [segundos] [AGG_ENV extra]
set -e
H=${AGG_HOST:-ark@$CONSOLE_IP}
cd /d/Projetos/ports/aggelos
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-26.04 bash /mnt/d/Projetos/ports/aggelos/scripts/wsl/build.sh 2>&1 | grep -E '^ok|rror|âncora|warning: (implicit|incompatible)' || true
scp -q build/bin/aggelos-nx $H:/roms/ports/aggelos/bin/aggelos-nx.new
scp -q dist/test/run-test.sh $H:/roms/ports/aggelos/run-test.sh.new
ssh $H "cd /roms/ports/aggelos; mv bin/aggelos-nx.new bin/aggelos-nx; mv run-test.sh.new run-test.sh; chmod +x bin/aggelos-nx; AGG_ENV='${2:-}' AGG_INPUT='${AGG_INPUT:-}' AGG_SHOTS='${AGG_SHOTS:-}' AGG_PERF_AT='${AGG_PERF_AT:-}' AGG_PERF_G='${AGG_PERF_G:-}' bash run-test.sh ${1:-40} >/tmp/agg-test.out 2>&1; grep -v '^MAP \|^HOST_CPU\|^NXC6\|^\[t2/gptk\]\|ROMFS_READ\|^Vm' reports/run.log | tail -${TAILN:-40}; echo; cat reports/mem.log reports/smaps-15.txt 2>/dev/null; ls /tmp/agg shaders 2>/dev/null | head -20"
