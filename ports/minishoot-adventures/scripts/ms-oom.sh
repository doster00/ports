#!/bin/bash
# RG43H: repete o caminho do 1.º teste do usuário (lançador, sem ES) e mede memória até o OOM.
# Uso: DM_EXTRA="VAR=x ..." INJ="150:a 155:a ..." ms-oom.sh <segundos>
# INJ: o front do host mapeia BTN_EAST ("b" no inject.py) para o A do Switch; "a" (BTN_SOUTH) é o B do Switch.
# Saídas em ~/ms-test: run.log (host), mem.log (a cada 5 s: RSS, swap, disponível, páginas da GPU, zram), inj.log.
# SHOTS="250 275": capturas PNG pelo host (shot_now -> dump/shot_<n>.png).
# Saves: cópia de minishootadventure/saves em ~/ms-test/save (os do usuário não mudam). Volume 0 e ES religado no fim.
T=${1:-300}; D=/roms/ports/minishootadventure; W=~/ms-test
INJ=${INJ:-"$(seq -s ' ' 120 5 290 | sed 's/\([0-9]*\)/\1:b/g')"}
mkdir -p $W/dump; rm -f $W/dump/shot_*.png $W/shot_now; rm -rf $W/save; cp -r $D/saves $W/save; cd $D || exit 1
cp ${HOSTBIN:-bin/ms-nvn} $W/ms-nvn; chmod +x $W/ms-nvn
restore() {
  pkill -f "$W/inject.py" 2>/dev/null
  amixer -q sset Playback 0% 2>/dev/null
  sudo -n perfoc off >/dev/null 2>&1; sudo -n perfnorm >/dev/null 2>&1
  echo 2016000 | sudo -n tee /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq >/dev/null; echo 900000000 | sudo -n tee /sys/class/devfreq/ff320000.gpu/max_freq >/dev/null
  sudo -n systemctl start emulationstation.service
  echo "restaurado $(date +%T)" >> $W/mem.log
}
trap restore EXIT
sudo -n systemctl stop emulationstation.service; sleep 2; sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null
[ "${PERFOC:-0}" = 1 ] && sudo -n perfoc on >/dev/null 2>&1
[ -n "${CPU_MAX:-}" ] && echo $CPU_MAX | sudo -n tee /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq >/dev/null
[ -n "${GPU_MAX:-}" ] && echo $GPU_MAX | sudo -n tee /sys/class/devfreq/ff320000.gpu/max_freq >/dev/null
echo "inicio $(date) T=$T extra=[${DM_EXTRA}] sha=$(sha256sum $W/ms-nvn | cut -c1-8) avail_mb=$(free -m | awk '/Mem:/{print $7}')" > $W/mem.log
gpu() { sudo -n cat /sys/kernel/debug/mali0/gpu_memory 2>/dev/null | awk 'NR==2{print $2*4/1024}'; }
zs() { awk '{printf "zram_orig%d/used%d", $1/1048576, $3/1048576}' /sys/block/zram0/mm_stat; }
MALLOC_ARENA_MAX=2 DM_ROMFS=$D/romfs DM_SAVE=$W/save DM_SPV_DIR=$D/spv DM_VK_POOL=0 DM_DUMP_DIR=$W/dump DM_VK_SG_STAGES=0 DM_OPMODE=1 \
  DM_AUDIO=${DM_AUDIO:-0} env ${DM_EXTRA} setsid $W/ms-nvn $D/nvn/patched > $W/run.log 2>&1 < /dev/null &
P=$!
python3 $W/inject.py "$INJ" > $W/inj.log 2>&1 &
for i in $(seq 1 $((T/5))); do
  sleep 5; [ -d /proc/$P ] || break
  for s in ${SHOTS}; do [ $((i*5)) = $s ] && touch $W/shot_now; done
  echo "$((i*5))s rss_mb=$(($(awk '/VmRSS/{print $2}' /proc/$P/status)/1024)) swap_mb=$(($(awk '/VmSwap/{print $2}' /proc/$P/status)/1024)) avail_mb=$(free -m | awk '/Mem:/{print $7}') gpu_mb=$(gpu) temp=$(cat /sys/class/thermal/thermal_zone0/temp) gpuhz=$(cat /sys/class/devfreq/ff320000.gpu/cur_freq) cpukhz=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) $(zs)" >> $W/mem.log
done
if [ -d /proc/$P ]; then kill -TERM $P; sleep 2; kill -KILL $P 2>/dev/null; echo "encerrado por tempo" >> $W/mem.log; else wait $P; echo "saiu rc=$?" >> $W/mem.log; fi
ls $W/dump >> $W/mem.log 2>/dev/null
dmesg --since "-6min" 2>/dev/null | tail -40 | grep -i -E "oom|killed process" | tail -3 >> $W/mem.log
