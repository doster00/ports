#!/bin/bash
# rebuild_probe.sh <nome> [segundos]: compila no WSL, envia o binário e roda probe.sh
cd "$(dirname "$0")/.."
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-26.04 bash /mnt/d/Projetos/ports/torchlight2-nx/scripts/build_tl2.sh 2>&1 | grep -v "recognized feature" | grep -E "error|patch_stage|BUILD_FAILED|tl2-nx$" 
[[ -f build/bin/tl2-nx ]] || exit 1
scp -q build/bin/tl2-nx ark@${CONSOLE_IP}:/roms/ports/torchlight2-nx/bin/ && bash scripts/probe.sh "$@"
grep -v "^Vm\|^librga\|^ctx=\|^Rga\|^FAULT_STACK\|^FAULT_REG" captures/logs/$1.log | grep -E "STOP|FAULT|EXIT|UNKNOWN_NULL|_REQUIRED" | grep -v UNKNOWN_NULL | tail -5 | cut -c1-300
