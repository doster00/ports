#!/bin/bash
# cmpbin.sh: A/B no título (100 s, sem entrada), alternando binários; esfria até < 62 °C entre rodadas
G=/roms/ports/nsmbw
sed 's|WiiCompiled\.vgx|${NSMBW_BIN:-WiiCompiled.vgx}|g' /tmp/vgxrun.sh > /tmp/vgxrunb.sh; chmod +x /tmp/vgxrunb.sh
cool() { for i in $(seq 1 90); do t=$(cat /sys/class/thermal/thermal_zone0/temp); [ $t -lt 62000 ] && break; sleep 5; done; echo "temp inicial $((t/1000)) C"; }
stat_bg() {
  ( sleep 55; pid=$(pidof -s $1) || exit 0
    echo ark | sudo -S perf stat -p "$pid" -x, -o /tmp/stat-$1.txt -e cycles:u,instructions:u,r01:u,r17:u -- sleep 20 2>/dev/null ) &
}
for round in 1 2; do
  for b in WiiCompiled.vgx WiiCompiled.pgo; do
    cool
    stat_bg $b
    NSMBW_BIN=$b /tmp/vgxrunb.sh 100 NSMBW_NO_REVERB=1 >/dev/null 2>&1
    wait
    printf '== %s rodada %s: ' $b $round
    bash /tmp/r36rates3.sh --log /tmp/vgxrun.log
    grep -E "Runtime error|fatal" /tmp/vgxrun.log | head -2
    awk -F, '{v[$3]=$1} END{ if (v["cycles:u"]) printf "   IPC %.3f  L1I/mil %.1f  L2refill/mil %.1f\n", v["instructions:u"]/v["cycles:u"], 1000*v["r01:u"]/v["instructions:u"], 1000*v["r17:u"]/v["instructions:u"] }' /tmp/stat-$b.txt 2>/dev/null
    rm -f /tmp/stat-$b.txt
  done
done
