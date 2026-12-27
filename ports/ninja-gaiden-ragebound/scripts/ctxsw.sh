#!/bin/sh
# Trocas de contexto por thread do ng-nx em 10 s (voluntárias+involuntárias). Rodar no console.
p=$(pgrep -x ng-nx | head -1); [ -z "$p" ] && { echo sem ng-nx; exit 1; }
snap() { for t in /proc/$p/task/*; do echo "$(basename $t) $(cat $t/comm | tr ' ' _) $(awk '/ctxt_switches/{s+=$2}END{print s}' $t/status)"; done; }
snap > /tmp/ctx1; sleep 10; snap > /tmp/ctx2
join /tmp/ctx1 /tmp/ctx2 2>/dev/null | awk '{d=($5-$3)/10; tot+=d; printf "%s %s %.0f/s\n",$1,$2,d}' | sort -k3 -t' ' -rn | head -12
awk 'NR==FNR{a[$1]=$3;next}{t+=$3-a[$1]}END{printf "TOTAL %.0f/s\n",t/10}' /tmp/ctx1 /tmp/ctx2
