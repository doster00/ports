#!/bin/bash
# strace_tid.sh <espera_s> <dur_s>: syscalls por thread (tid) do tl2-nx; saída reports/strace-tid.txt
r=/roms/ports/torchlight2-nx/reports
sleep "$1"
pid=$(pgrep -f bin/tl2-nx | head -1)
[[ -n $pid ]] || { echo STRACE_NO_PID; exit 1; }
sudo -n timeout -s INT "$2" strace -f -qq -p "$pid" -o /tmp/st.txt >/dev/null 2>&1
sudo -n awk '{split($2,a,"(");n[$1" "a[1]]++} END{for(k in n)print n[k],k}' /tmp/st.txt | sort -rn | head -40 > $r/strace-tid.txt
ls /proc/$pid/task | while read t; do echo "$t $(cat /proc/$pid/task/$t/comm) $(awk '{print $14+$15}' /proc/$pid/task/$t/stat)"; done > $r/tasks.txt
echo STRACE_DONE pid=$pid
