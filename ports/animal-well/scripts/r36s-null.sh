#!/bin/bash
# R36S: Animal Well (Switch) no dmhost SEM GPU (backend NVN null) por $1 s; para o ES, overcommit=1 só durante o teste; religa o ES com volume 30%.
T=${1:-90}; D=~/aw-switch; cd $D || exit 1; mkdir -p save
[ -e patched ] || ln -s /roms/ports/animalwell/patched patched
OC=$(cat /proc/sys/vm/overcommit_memory)
sudo -n systemctl stop emulationstation.service; sleep 2
sudo -n sysctl -q vm.overcommit_memory=${DM_OC:-1}
echo "inicio $(date) oc=$(cat /proc/sys/vm/overcommit_memory) avail_mb=$(free -m | awk '/Mem:/{print $7}') temp=$(cat /sys/class/thermal/thermal_zone0/temp)" > rss.log
DM_DBG=${DM_DBG:-1} DM_SAVE=$D/save setsid ./dmhost patched > run.log 2>&1 < /dev/null &
P=$!
for i in $(seq 1 $((T/5))); do
  sleep 5; [ -d /proc/$P ] || break
  echo "$((i*5))s rss_kb=$(awk '/VmRSS/{print $2}' /proc/$P/status) thr=$(ls /proc/$P/task | wc -l) avail_mb=$(free -m | awk '/Mem:/{print $7}') load=$(cut -d' ' -f1 /proc/loadavg) temp=$(cat /sys/class/thermal/thermal_zone0/temp)" >> rss.log
done
if [ -d /proc/$P ]; then top -b -H -n1 -p $P | head -20 >> rss.log; kill -TERM $P; sleep 2; kill -KILL $P 2>/dev/null; echo "encerrado por tempo" >> rss.log; else wait $P; echo "saiu rc=$?" >> rss.log; fi
sudo -n sysctl -q vm.overcommit_memory=$OC
dmesg | tail -5 | grep -i -E "oom|killed" >> rss.log
amixer -q sset Playback 30% 2>/dev/null
sudo -n systemctl start emulationstation.service
echo "fim oc=$(cat /proc/sys/vm/overcommit_memory)" >> rss.log
