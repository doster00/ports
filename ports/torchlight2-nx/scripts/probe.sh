#!/bin/bash
# probe.sh <nome> [segundos]: envia run-probe.sh, roda no R36S e traz o log para captures/logs/<nome>.log
cd "$(dirname "$0")/.."
h=ark@${CONSOLE_IP}; d=/roms/ports/torchlight2-nx
scp -q dist/tl2-nx/run-probe.sh dist/tl2-nx/memory-reserve.sh dist/tl2-nx/inject.py dist/tl2-nx/NEXTOSSETTINGS.txt dist/tl2-nx/port_clocks.py $h:$d/ && [[ -f dist/tl2-nx/probe.env ]] && scp -q dist/tl2-nx/probe.env $h:$d/
ssh -o BatchMode=yes $h "cd $d && timeout $(( ${2:-60} + 30 )) ./run-probe.sh ${2:-60}; cat reports/last.log" > captures/logs/$1.log
wc -l captures/logs/$1.log
