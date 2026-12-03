#!/bin/bash
# R36S: Animal Well (Switch) com imagem (Vulkan 1.0 + painel por DRM) por $1 s; capturas nos segundos de $2 ("20 40").
# Para o ES e religa no fim com volume 30%. Saída: ~/aw-switch/{run.log,rss.log,shot-*.bgra}
if pgrep -f "dmhost patched" >/dev/null; then echo "o jogo está aberto (menu): feche antes do teste"; exit 3; fi
T=${1:-60}; SHOTS=${2:-"30 50"}; D=~/aw-switch; cd $D || exit 1; mkdir -p save cache
[ -e patched ] || ln -s /roms/ports/animalwell/patched patched
[ -e spv ] || ln -s /roms/ports/animalwell/spv spv
rm -f shot-*.bgra shot_now prof_now; mkdir -p dump
sudo -n systemctl stop emulationstation.service; sleep 2
echo "inicio $(date) avail_mb=$(free -m | awk '/Mem:/{print $7}') temp=$(cat /sys/class/thermal/thermal_zone0/temp)" > rss.log
DM_AUDIO=${DM_AUDIO:-1} DM_VK_POOL=0 DM_SAVE=$D/save DM_PIPELINE_CACHE=$D/cache/pipeline.cache DM_SPV_DIR=$D/spv DM_FRONT_SHOT=$D DM_DUMP_DIR=$D/dump \
  setsid ./dmhost-vk patched > run.log 2>&1 < /dev/null &
P=$!
for i in $(seq 1 $((T/5))); do
  sleep 5; [ -d /proc/$P ] || break
  for s in $SHOTS; do [ $((i*5)) = $s ] && touch $D/shot_now; done
  [ $((i*5)) = "${PROF_AT:-0}" ] && touch $D/prof_now
  echo "$((i*5))s rss_kb=$(awk '/VmRSS/{print $2}' /proc/$P/status) avail_mb=$(free -m | awk '/Mem:/{print $7}') swap_mb=$(free -m | awk '/Swap:/{print $3}') load=$(cut -d' ' -f1 /proc/loadavg) temp=$(cat /sys/class/thermal/thermal_zone0/temp)" >> rss.log
done
if [ -d /proc/$P ]; then top -b -H -n1 -p $P | head -16 | tail -10 >> rss.log; kill -TERM $P; sleep 3; kill -KILL $P 2>/dev/null; echo "encerrado por tempo" >> rss.log; else wait $P; echo "saiu rc=$?" >> rss.log; fi
dmesg | tail -20 | grep -i -E "oom|killed|mali" | tail -5 >> rss.log
amixer -q sset Playback 30% 2>/dev/null
sudo -n systemctl start emulationstation.service
echo fim >> rss.log
