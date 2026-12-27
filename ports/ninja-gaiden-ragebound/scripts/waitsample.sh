# roda no console: amostra 15 s (a cada 50 ms) o que cada thread ativa do jogo espera
p=$(pgrep -x terminator2d-ne | head -1); [ -z "$p" ] && { echo sem-jogo; exit 1; }
cp /proc/$p/maps /tmp/ws.maps
i=0; while [ $i -lt 300 ]; do
  for t in /proc/$p/task/*; do id=${t##*/}
    echo "$id $(cut -d' ' -f3 $t/stat 2>/dev/null) $(cat $t/wchan 2>/dev/null) $(cut -d' ' -f1,9 $t/syscall 2>/dev/null) $(cat $t/comm)"
  done; i=$((i+1)); [ $((i%20)) -eq 0 ] && echo "GPU $(cat /sys/class/devfreq/*.gpu/load) $(cat /sys/class/thermal/thermal_zone0/temp)"; sleep 0.05
done > /tmp/ws.txt
echo ok
