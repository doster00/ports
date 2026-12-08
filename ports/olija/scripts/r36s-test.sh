#!/bin/bash
# Teste do Olija no R36S. Uso: r36s-test.sh <segundos> <tag> [zram_extra_MB] [shots: lista de segundos]
# Variáveis opcionais: REQ="200:census.req 205:gccensus.req" (arquivos de pedido do ua_host + smaps/mali no mesmo instante),
#   INJ="190:start 200:a" (inject.py), PORTENV="UA_X=1 UA_Y=2" (acrescentado ao port.env só nesta sessão).
# zram extra só nesta sessão (hot_add, removida no fim; zram0 do firmware intacta). O kernel 4.4 do R36S só tem lzo/deflate.
T=${1:-150}; TAG=${2:-t1}; ZX=${3:-0}; SHOTS=" ${4:-60 120 180 240 290} "
G=/roms/ports/olija; O=/tmp/olija-$TAG; rm -rf $O; mkdir -p $O
VOL=$(amixer sget Playback 2>/dev/null | grep -o '[0-9]*%' | head -1)
echo "vol antes: $VOL ZX=$ZX apk=$(sha256sum $G/Olija.apk | cut -c1-12) PORTENV=$PORTENV REQ=$REQ INJ=$INJ" > $O/info.txt
ZN=
# governador/limites de CPU, GPU e DDR (para conferir que port_clocks.py restaura tudo)
clk() { for d in /sys/devices/system/cpu/cpufreq/policy0 /sys/class/devfreq/*; do
  [ -d $d ] || continue
  if [ -f $d/scaling_governor ]; then echo -n "cpu:$(cat $d/scaling_governor),$(cat $d/scaling_min_freq)-$(cat $d/scaling_max_freq) "
  else echo -n "${d##*/}:$(cat $d/governor),$(cat $d/min_freq)-$(cat $d/max_freq) "; fi; done; }
echo "relógios antes: $(clk)" >> $O/info.txt
rm -f /tmp/olija-frames.txt
[ -n "$PORTENV" ] && { cp $G/port.env $O/port.env.orig; for kv in $PORTENV; do echo "export $kv" >> $G/port.env; done; }
fim() {
  p=$(pgrep -x ua_host); [ -n "$p" ] && kill $p; sleep 4; p=$(pgrep -x ua_host); [ -n "$p" ] && kill -9 $p
  for x in $(ps -eo pid,args | awk '/[e]xitwatch.py|[g]ptokeyb|[i]nject.py/{print $1}'); do sudo kill $x 2>/dev/null; done
  # o launcher restaura os relógios (port_clocks.py restore) depois que o ua_host sai: esperar por ele antes do perfnorm
  for w in $(seq 1 15); do pgrep -f "bash /roms/ports/Olija.sh" >/dev/null || break; sleep 1; done
  echo "relógios depois: $(clk)" >> $O/info.txt
  sudo perfnorm >/dev/null 2>&1
  [ -f /tmp/olija-frames.txt ] && mv /tmp/olija-frames.txt $O/frames.txt
  [ -f $O/port.env.orig ] && cp $O/port.env.orig $G/port.env
  if [ -n "$ZN" ]; then sudo /usr/sbin/swapoff /dev/zram$ZN 2>/dev/null; echo $ZN | sudo tee /sys/class/zram-control/hot_remove >/dev/null; fi
  cp $G/log.txt $O/ 2>/dev/null; ls $G/shot-*.ppm >> $O/info.txt 2>/dev/null
  dmesg | grep -iE "killed process" | tail -2 >> $O/info.txt
  sudo systemctl start emulationstation
  sleep 6; amixer -q sset Playback ${VOL:-30%} 2>/dev/null
  echo fim >> $O/info.txt
}
sudo systemctl stop emulationstation; sleep 2
if [ "$ZX" -gt 0 ]; then
  ZN=$(sudo cat /sys/class/zram-control/hot_add)
  echo lz4 | sudo tee /sys/block/zram$ZN/comp_algorithm >/dev/null 2>&1
  echo $((ZX*1024*1024)) | sudo tee /sys/block/zram$ZN/disksize >/dev/null
  sudo /usr/sbin/mkswap /dev/zram$ZN >/dev/null && sudo /usr/sbin/swapon -p 10 /dev/zram$ZN || echo "zram extra falhou" >> $O/info.txt
  echo "zram$ZN $(cat /sys/block/zram$ZN/comp_algorithm)" >> $O/info.txt
fi
amixer -q sset Playback 0% 2>/dev/null
rm -f $G/shot-*.ppm
setsid nohup bash "/roms/ports/Olija.sh" > $O/launcher.log 2>&1 < /dev/null &
[ -n "$INJ" ] && { sleep 1; setsid nohup sudo python3 $G/inject.py "$INJ" > $O/inject.log 2>&1 < /dev/null & }
zs() { for z in /sys/block/zram*; do awk -v n=${z##*/} '{printf "%s:orig%d/used%d ", n, $1/1048576, $3/1048576}' $z/mm_stat; done; }
snap() {  # smaps resumido + memória da Mali no instante do pedido
  p=$(pgrep -x ua_host | head -1); [ -z "$p" ] && return
  { echo "== $1 s"; awk '/^[0-9a-f]+-[0-9a-f]+ /{n=$6; if(n=="")n="[anon]"} /^Rss:/{r[n]+=$2} /^Swap:/{s[n]+=$2} END{for(k in r) printf "%8d %8d %s\n", r[k]+s[k], s[k], k}' /proc/$p/smaps | sort -rn | head -14
    sudo cat /sys/kernel/debug/mali0/gpu_memory 2>/dev/null | head -8; grep -E "MemAvail|Cached|AnonPages|Shmem" /proc/meminfo; } >> $O/snap.txt
}
for i in $(seq 1 $((T/5))); do
  sleep 5
  p=$(pgrep -x ua_host | head -1)
  echo "$((i*5))s $( [ -n "$p" ] && awk '/VmRSS|VmSwap/{printf "%s %d ",$1,$2/1024}' /proc/$p/status) avail=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) $(zs) t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000))" >> $O/mem.txt
  case "$SHOTS" in *" $((i*5)) "*) touch $G/shot.req;; esac
  for r in $REQ; do [ "${r%%:*}" = "$((i*5))" ] && { touch $G/${r#*:}; snap $((i*5)); }; done
  [ -f $O/stop ] && break
  [ -z "$p" ] && [ $i -gt 6 ] && { echo "ua_host saiu aos $((i*5)) s" >> $O/info.txt; break; }
done
fim
