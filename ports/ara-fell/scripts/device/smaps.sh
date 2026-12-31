#!/bin/bash
# smaps.sh <segundos> <passo>: MB por tipo de mapa do ua_host ao longo do tempo
for i in $(seq 0 $2 $1); do sleep $2; p=$(pgrep -x ua_host | head -1); [ -z "$p" ] && { echo fim; continue; }
sudo awk -v t=$i 'function put(){if(n!="")R[n]+=r} /^[0-9a-f]+-[0-9a-f]+ /{put(); r=0; n=$6; if(n=="")n="anon"; sub(/.*\//,"",n); if(n ~ /mali/)n="mali"; next} /^Rss:/{r=$2} END{put(); s="";for(k in R)if(R[k]>6000)s=s" "k"="int(R[k]/1024); print t"s"s}' /proc/$p/smaps
sudo head -3 /sys/kernel/debug/mali0/gpu_memory 2>/dev/null | tail -1; done
