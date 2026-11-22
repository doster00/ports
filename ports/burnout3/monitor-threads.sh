for i in $(seq 1 600); do P=$(ps -eo pid,args | awk '/[.]\/burnout3/{print $1}' | head -1); [ -n "$P" ] && break; sleep 1; done
[ -z "$P" ] && { echo "jogo nao abriu em 10 min"; exit 0; }
echo "pid=$P"; sleep 10; for t in /proc/$P/task/*; do echo "$(cat $t/comm) $(grep Cpus_allowed_list $t/status | cut -f2)"; done | grep -E "guest-main|nv2a-ack|mcpx-apu|sdl-main"
snap() { for t in /proc/$P/task/*; do echo "$(cat $t/comm 2>/dev/null) $(awk '{print $14+$15}' $t/stat 2>/dev/null)"; done; }
for k in $(seq 1 16); do
  snap > /tmp/m.a; sleep 15; snap > /tmp/m.b
  [ -d /proc/$P ] || { echo "jogo fechou"; break; }
  echo "=== $(date +%T) gpu=$(cat /sys/class/devfreq/*gpu*/load 2>/dev/null) temp=$(cat /sys/class/thermal/thermal_zone0/temp) $(grep -oE 'flips [0-9]+ \([0-9.]+/s\)' /roms/ports/takedawn/log.txt | tail -1)"
  awk 'NR==FNR{a[$1]+=$2;next}{b[$1]+=$2}END{for(n in b){d=(b[n]-a[n])/15; if(d>=3) printf "  %-16s %3d%%\n", n, d}}' /tmp/m.a /tmp/m.b | sort -k2 -rn
done
