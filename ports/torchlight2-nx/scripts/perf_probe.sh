#!/bin/bash
# perf_probe.sh <espera_s> <dur_s>: no aparelho, espera o tl2-nx chegar ao menu e grava perf (sem pilha) por dur_s.
# Saída: /roms/ports/torchlight2-nx/reports/perf-{tid,dso,sym}.txt
r=/roms/ports/torchlight2-nx/reports
sleep "$1"
pid=$(pgrep -f bin/tl2-nx | head -1)
[[ -n $pid ]] || { echo PERF_NO_PID; exit 1; }
cd /tmp && sudo -n perf record -F 499 -p "$pid" -o /tmp/tl2.perf -- sleep "$2" >/dev/null 2>&1
sudo -n chmod 644 /tmp/tl2.perf
perf report -i /tmp/tl2.perf --stdio --sort tid 2>/dev/null | grep -v "^#" | head -25 > $r/perf-tid.txt
perf report -i /tmp/tl2.perf --stdio --sort tid,dso 2>/dev/null | grep -v "^#" | head -40 > $r/perf-dso.txt
perf report -i /tmp/tl2.perf --stdio --sort tid,dso,sym 2>/dev/null | grep -v "^#" | head -120 > $r/perf-sym.txt
echo PERF_DONE pid=$pid
