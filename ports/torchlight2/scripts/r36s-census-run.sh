#!/bin/bash
# Teste de censo: fase com GF=1 + lista de pools NVN; censo do heap e smaps do host nos segundos de $CENSUS (padrão 480 600).
W=~/tl-test; rm -f $W/census-*.tsv $W/census.txt
( for i in $(seq 1 60); do P=$(pgrep -f tl-test/tl-nvn | head -1); [ -n "$P" ] && break; sleep 1; done; T0=$(date +%s)
  for s in ${CENSUS:-480 600}; do while [ $(( $(date +%s) - T0 )) -lt $s ]; do sleep 2; done; [ -d /proc/$P ] || break
    { echo "== ${s}s"; sudo -n python3 $W/census.py $P $W/census-$s.tsv
      sudo -n cat /proc/$P/smaps_rollup 2>/dev/null | grep -E 'Rss|Pss_|Anon|Swap|Shared|Private'
      sudo -n awk '/^[0-9a-f]+-/{reg=$1; name=$6; if(name=="")name="[anon]"; next} /^Rss:/{r=$2} /^Swap:/{if(r+$2>8192) printf "%8d rss %8d swap %s %s\n", r, $2, reg, name}' /proc/$P/smaps | sort -rn | head -15
    } >> $W/census.txt 2>&1; done ) &
GF=1 SHOTS="${SHOTS:-300 420 480 600}" DM_EXTRA="DM_KEYS=70:Plus~0.4*7/8,135:A~0.4,140:A~0.4 DM_CTL=$W/control DM_OPMODE=0 VK_ICD_FILENAMES=/home/ark/malisx2pkg/icd.json DM_READ_MMAP_MB=64 DM_NVN_VLOG=1 $EXTRA" ~/tl-boot.sh ${T:-620}
wait
