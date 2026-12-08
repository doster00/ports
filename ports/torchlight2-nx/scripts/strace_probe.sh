#!/bin/bash
# strace_probe.sh <espera_s> <dur_s>: conta syscalls de todas as threads do tl2-nx (diagnóstico).
r=/roms/ports/torchlight2-nx/reports
sleep "$1"
pid=$(pgrep -f bin/tl2-nx | head -1)
[[ -n $pid ]] || { echo STRACE_NO_PID; exit 1; }
sudo -n timeout -s INT "$2" strace -f -c -p "$pid" -o $r/strace.txt >/dev/null 2>&1
echo STRACE_DONE pid=$pid
