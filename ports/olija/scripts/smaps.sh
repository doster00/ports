# smaps.sh <pid> : soma Rss+Swap por mapeamento (kB), maiores primeiro
awk '/^[0-9a-f]+-[0-9a-f]+ /{n=$6; if(n=="")n="[anon]"} /^Rss:/{r[n]+=$2} /^Swap:/{s[n]+=$2} END{for(k in r) printf "%8d %8d %s\n", r[k]+s[k], s[k], k}' /proc/$1/smaps | sort -rn | head -12
