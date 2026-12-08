#!/bin/bash
# R36S: Chained Echoes (Switch) no dmhost por $1 s; mede RSS/zram; para e religa o ES (volume 0).
# ZX=<MB>   zram extra só nesta sessão (hot_add, removida no fim; zram0 do firmware intacta). 0 = sem.
# VMTUNE=1  page-cluster=0, swappiness=100, min_free_kbytes>=16384, vfs_cache_pressure=50 (restaurados no fim)
# SHOTS="70 85"  segundos em que pede captura PNG ao próprio host (shot_now → $W/dump/shot_<n>.png)
# DM_EXTRA="VAR=x ..."  variáveis extras para o host
T=${1:-90}; D=/roms/ports/chainedechoes; W=~/ce-test; ZX=${ZX:-0}; VMTUNE=${VMTUNE:-1}
mkdir -p $W/save $W/dump; rm -f $W/dump/shot_*.png $W/shot_now; cd $D || exit 1
cp bin/ce-nvn $W/ce-nvn; chmod +x $W/ce-nvn
V=/proc/sys/vm; OLD="$(cat $V/page-cluster) $(cat $V/swappiness) $(cat $V/min_free_kbytes) $(cat $V/vfs_cache_pressure)"; ZN=
restore() {
  [ "$VMTUNE" = 1 ] && { set -- $OLD; echo $1 | sudo -n tee $V/page-cluster >/dev/null; echo $2 | sudo -n tee $V/swappiness >/dev/null
    echo $3 | sudo -n tee $V/min_free_kbytes >/dev/null; echo $4 | sudo -n tee $V/vfs_cache_pressure >/dev/null; }
  if [ -n "$ZN" ]; then sudo -n /usr/sbin/swapoff /dev/zram$ZN 2>/dev/null; echo $ZN | sudo -n tee /sys/class/zram-control/hot_remove >/dev/null; fi
  amixer -q sset Playback 0% 2>/dev/null
  sudo -n systemctl start emulationstation.service
  echo "restaurado vm=[$(cat $V/page-cluster) $(cat $V/swappiness) $(cat $V/min_free_kbytes) $(cat $V/vfs_cache_pressure)] swaps=$(tail -n +2 /proc/swaps | awk '{print $1}' | tr '\n' ' ')" >> $W/rss.log
}
trap restore EXIT
sudo -n systemctl stop emulationstation.service; sleep 2; sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null
if [ "$ZX" -gt 0 ]; then ZN=$(sudo -n cat /sys/class/zram-control/hot_add)
  echo lz4 | sudo -n tee /sys/block/zram$ZN/comp_algorithm >/dev/null 2>&1
  echo $((ZX*1024*1024)) | sudo -n tee /sys/block/zram$ZN/disksize >/dev/null
  sudo -n /usr/sbin/mkswap /dev/zram$ZN >/dev/null && sudo -n /usr/sbin/swapon -p 10 /dev/zram$ZN || { echo "zram extra falhou" > $W/rss.log; exit 1; }
fi
[ "$VMTUNE" = 1 ] && { echo 0 | sudo -n tee $V/page-cluster >/dev/null; echo 100 | sudo -n tee $V/swappiness >/dev/null
  [ $(cat $V/min_free_kbytes) -lt 16384 ] && echo 16384 | sudo -n tee $V/min_free_kbytes >/dev/null; echo 50 | sudo -n tee $V/vfs_cache_pressure >/dev/null; }
echo "inicio $(date) T=$T ZX=$ZX zn=$ZN alg=$(cat /sys/block/zram$ZN/comp_algorithm 2>/dev/null) VMTUNE=$VMTUNE extra=[${DM_EXTRA}] sha=$(sha256sum $W/ce-nvn | cut -c1-8) avail_mb=$(free -m | awk '/Mem:/{print $7}')" > $W/rss.log
zs() { for z in /sys/block/zram*; do awk -v n=${z##*/} '{printf "%s:orig%d/used%d ", n, $1/1048576, $3/1048576}' $z/mm_stat; done; }
MALLOC_ARENA_MAX=2 DM_ROMFS=$D/romfs DM_SAVE=$W/save DM_DUMP_DIR=$W/dump DM_DBG=${DM_DBG:-1} DM_VK_POOL=0 DM_AUDIO=${DM_AUDIO:-0} env ${DM_EXTRA} setsid $W/ce-nvn $D/nvn/patched > $W/run.log 2>&1 < /dev/null &
P=$!
for i in $(seq 1 $((T/5))); do
  sleep 5; [ -d /proc/$P ] || break
  for s in ${SHOTS}; do [ $((i*5)) = $s ] && touch $W/shot_now; done
  echo "$((i*5))s rss_kb=$(awk '/VmRSS/{print $2}' /proc/$P/status) swap_kb=$(awk '/VmSwap/{print $2}' /proc/$P/status) avail_mb=$(free -m | awk '/Mem:/{print $7}') temp=$(cat /sys/class/thermal/thermal_zone0/temp) $(zs)" >> $W/rss.log
done
if [ -d /proc/$P ]; then kill -TERM $P; sleep 2; kill -KILL $P 2>/dev/null; echo "encerrado por tempo" >> $W/rss.log; else wait $P; echo "saiu rc=$?" >> $W/rss.log; fi
dmesg | tail -30 | grep -i -E "oom|killed|lowmem" | tail -4 >> $W/rss.log
ls -la $W/dump/*.png >> $W/rss.log 2>/dev/null
