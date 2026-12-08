#!/bin/sh
# Grava syscalls do processo por 3 s depois de $1 segundos e agrega tempo por thread e syscall (com perf).
sleep ${1:-150}
PID=$(pidof cryptcustodian-nx)
[ -n "$PID" ] || { echo "sem processo" > /tmp/cc-sys.txt; exit 0; }
sudo perf record -q -e raw_syscalls:sys_enter -e raw_syscalls:sys_exit -p $PID -o /tmp/cc-sys.data -- sleep 3 >/dev/null 2>&1
sudo perf script -i /tmp/cc-sys.data -F tid,time,event,trace 2>/dev/null | awk '
 { tid=$1; t=$2; sub(":","",t); ev=$3;
   if (ev ~ /sys_enter/) { match($0,/NR [0-9]+/); nr=substr($0,RSTART+3,RLENGTH-3); st[tid]=t; cur[tid]=nr }
   else if (ev ~ /sys_exit/ && (tid in st)) { d=(t-st[tid])*1000; k=tid" nr="cur[tid]; sum[k]+=d; cnt[k]++; if (d>mx[k]) mx[k]=d; delete st[tid] } }
 END { for (k in sum) if (sum[k] > 20) printf "%s total_ms=%.1f n=%d max_ms=%.2f\n", k, sum[k], cnt[k], mx[k] }' | sort -t= -k3 -rn > /tmp/cc-sys.txt
ps -T -p $PID -o tid,comm,pcpu >> /tmp/cc-sys.txt
