#!/bin/bash
P=/roms/ports/aggelos; S=/tmp/agg-saves-fl
rm -rf $S; mkdir -p $S; cp -p $P/saves/* $S/
( for i in $(seq 1 30); do sleep 1; PID=$(pgrep -x aggelos-nx) && break; done
  sleep 62; sudo python3 /tmp/objdump.py $PID -1 0x40 3 | grep '^#' | awk '{print $2}' > /tmp/addrs.txt
  sudo python3 - $PID /tmp/addrs.txt > /tmp/maps-hit.txt <<'PY'
import sys
pid=sys.argv[1]; addrs=[int(l,16) for l in open(sys.argv[2])]
cur=None; out=[]
for line in open(f"/proc/{pid}/smaps"):
    p=line.split()
    if '-' in p[0] and len(p)>=5 and all(c in '0123456789abcdef-' for c in p[0]):
        a,b=[int(x,16) for x in p[0].split('-')]; cur=(a,b,line.strip(),[])
        if any(a<=x<b for x in addrs): out.append(cur)
    elif cur and cur in out: cur[3].append(line.strip())
for a,b,h,rest in out: print(h); print("  "+" | ".join(r for r in rest if r.split(':')[0] in ('Size','Rss','AnonHugePages','VmFlags','THPeligible')))
PY
  sudo perf stat -e cycles,instructions,r16,r17,r13,r05 -t $PID -- sleep 3 2> /tmp/ps.txt ) &
cd $P; AGG_ENV="T2_SAVE_DIR=$S" AGG_INPUT="40:start 46:b 53:b 60:b" AGG_SHOTS="66" bash run-test.sh 72 > /tmp/agg-fl.out 2>&1
wait
cat /tmp/addrs.txt /tmp/maps-hit.txt /tmp/ps.txt
