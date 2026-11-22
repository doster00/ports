#!/bin/bash
# teste longo na biblioteca: TOTAL s; amostra temperatura/clocks a cada 30 s. EXTRA= variaveis
( while sleep 30; do echo "$(date +%T) temp=$(cat /sys/class/thermal/thermal_zone0/temp) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) gpu=$(cat /sys/class/devfreq/ff320000.gpu/cur_freq) gload=$(cat /sys/class/devfreq/ff320000.gpu/load)"; done ) > /tmp/temps.log & S=$!
TOTAL=${TOTAL:-900} EXTRA="$EXTRA" bash /home/ark/go-game.sh > /tmp/long.out 2>&1
kill $S
grep -E '^temp|saiu' /tmp/long.out
awk '/st\/fps/ {n++; printf "%s ", $2; if (n%10==0) print ""} END {print ""}' /roms/ports/seaofstars/launch.log
awk 'NR%2==0' /tmp/temps.log
grep -E 'sos/feat\].*SetActive|sos/set\]|escala' /roms/ports/seaofstars/launch.log | awk '!s[$0]++' | head
