P=$(pidof WiiCompiled.vgx) || { echo "jogo nao esta rodando"; exit; }
echo "== memoria"; free -m | head -2; grep -E "VmRSS|VmSwap|Threads" /proc/$P/status
echo "== cpu (2 s)"; read a b c d e f g h rest < <(grep '^cpu ' /proc/stat); t1=$((b+c+d+e+f+g+h)); i1=$e
for k in 0 1 2 3; do eval "c${k}_1=\"\$(grep '^cpu$k ' /proc/stat)\""; done
ps -L -o tid=,comm=,time= -p $P > /tmp/t1
declare -A T1; while read tid comm tm; do T1[$tid]=$(awk -v t=$tid '{print $14+$15}' /proc/$P/task/$tid/stat 2>/dev/null); done < /tmp/t1
sleep 2
read a b c d e f g h rest < <(grep '^cpu ' /proc/stat); t2=$((b+c+d+e+f+g+h)); i2=$e
echo "total: $(( 100 - 100*(i2-i1)/(t2-t1) ))% de 4 nucleos"
for k in 0 1 2 3; do eval "x=\"\$c${k}_1\""; set -- $x; u1=$(($2+$3+$4+$5+$6+$7+$8)); id1=$5; set -- $(grep "^cpu$k " /proc/stat); u2=$(($2+$3+$4+$5+$6+$7+$8)); id2=$5; echo "  cpu$k: $(( 100 - 100*(id2-id1)/(u2-u1) ))%  $(( $(cat /sys/devices/system/cpu/cpu$k/cpufreq/scaling_cur_freq)/1000 )) MHz"; done
echo "== threads (% de 1 nucleo)"
for tid in "${!T1[@]}"; do n=$(awk '{print $14+$15}' /proc/$P/task/$tid/stat 2>/dev/null); [ -n "$n" ] && d=$(( (n-${T1[$tid]})/2 )) && [ $d -gt 0 ] && echo "  $d% $(cat /proc/$P/task/$tid/comm) ($tid)"; done | sort -rn | head -8
echo "== gpu"; for f in /sys/class/devfreq/*gpu*/cur_freq /sys/class/devfreq/*.gpu/cur_freq; do [ -f $f ] && echo "freq $(( $(cat $f)/1000000 )) MHz ($f)"; done
for f in /sys/class/devfreq/*gpu*/load /sys/class/devfreq/*.gpu/load /sys/devices/platform/*gpu*/utilisation; do [ -f $f ] && echo "carga: $(cat $f)"; done
echo "== dmc"; for f in /sys/class/devfreq/dmc/cur_freq; do [ -f $f ] && echo "$(( $(cat $f)/1000000 )) MHz"; done
echo "== temperatura"; for z in /sys/class/thermal/thermal_zone*; do echo "  $(cat $z/type): $(( $(cat $z/temp)/1000 )) C"; done
echo "== bateria"; for b in /sys/class/power_supply/*; do [ -f $b/current_now ] && echo "  $(basename $b): $(cat $b/capacity 2>/dev/null)%  corrente $(( $(cat $b/current_now)/1000 )) mA  tensao $(( $(cat $b/voltage_now 2>/dev/null || echo 0)/1000 )) mV  $(cat $b/status 2>/dev/null)"; done
