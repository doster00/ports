#!/bin/bash
# perf_g.sh <espera_s> <dur_s>: perf -g do processo; resume as cadeias do kernel das amostras no ponto quente.
sleep "$1"
pid=$(pgrep -f bin/tl2-nx | head -1)
[[ -n $pid ]] || { echo PERF_NO_PID; exit 1; }
cd /tmp && sudo -n perf record -g -F 299 -p "$pid" -o /tmp/tlg.perf -- sleep "$2" >/dev/null 2>&1
sudo -n perf script -i /tmp/tlg.perf -F tid,ip 2>/dev/null > /tmp/tlg.txt
echo PERF_DONE
