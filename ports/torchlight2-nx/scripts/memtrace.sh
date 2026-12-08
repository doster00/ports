#!/bin/bash
# memtrace.sh <segundos>: no R36S (kernel 4.4, sem smaps_rollup), soma /proc/<pid>/smaps do tl2-nx a cada 1 s
end=$((SECONDS+$1))
while ((SECONDS<end)); do
  p=$(pidof tl2-nx)
  if [[ -n $p ]]; then
    s=$(sudo awk '/^(Rss|Anonymous|Swap|Private_Dirty|Private_Clean):/{a[$1]+=$2} END{for(k in a)printf "%s%d ",k,a[k]/1024}' /proc/$p/smaps 2>/dev/null)
    echo "t=$SECONDS $s avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) swapfree=$(awk '/SwapFree/{print int($2/1024)}' /proc/meminfo)"
    a=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)
    if (( a < 260 && ! dumped )); then dumped=1
      sudo awk '/^[0-9a-f]+-[0-9a-f]+ /{r=$1" "$6} /^Rss:/{rss=$2} /^Anonymous:/{if(rss>4096)printf "REGION %s rss=%dM anon=%dM\n",r,rss/1024,$2/1024}' /proc/$p/smaps | sort -t= -k2 -n -r | head -15
    fi
  fi
  sleep 1
done
