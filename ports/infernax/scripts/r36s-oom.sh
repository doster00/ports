#!/bin/bash
# Rodada OOM do Infernax no R36S: amostra memoria a cada 2 s. Restaura ES, volume, servicos e zram ao fim.
# uso: r36s-oom.sh <rotulo> <segundos>
# env: SVC=1 (para smbd nmbd es-status-daemon), ZRAM_MB=<n> (recria zram0), DATA=<bundle>, SAVESRC=<dir save>,
#      DM_KEYS=..., EXTRA_ENV="A=1 B=2" (variaveis DM_* extras do host)
set -u
label=${1:?rotulo}; duration=${2:-80}
[[ $label =~ ^[a-zA-Z0-9_-]+$ ]] || exit 2
P=/roms/ports/infernax; W=$HOME/infx; out=$W/results/$label
mkdir -p "$out/save" "$out/shots"
exec >"$out/runner.log" 2>&1
p=; es=$(systemctl is-active emulationstation || true); stopped=
zr_orig=$(cat /sys/block/zram0/disksize)
cleanup() {
  [ -n "$p" ] && pkill -TERM -f "infernax-nvn nvn/patched" 2>/dev/null; sleep 3; pkill -KILL -f "infernax-nvn nvn/patched" 2>/dev/null
  [ -n "${sam:-}" ] && kill $sam 2>/dev/null
  mountpoint -q "$P/gamedata/romfs/Data/data.unity3d" 2>/dev/null && sudo -n umount "$P/gamedata/romfs/Data/data.unity3d"
  if [ -n "${ZRAM_MB:-}" ]; then
    sudo -n swapoff /dev/zram0; echo 1 | sudo -n tee /sys/block/zram0/reset >/dev/null
    echo "$zr_orig" | sudo -n tee /sys/block/zram0/disksize >/dev/null
    sudo -n mkswap /dev/zram0 >/dev/null; sudo -n swapon -p 5 /dev/zram0
  fi
  for s in $stopped; do sudo -n systemctl start $s; done
  if [ "$es" = active ]; then sudo -n systemctl start emulationstation; sleep 2; amixer -q sset Playback 30% || true; fi
  grep -E "SwapTotal|SwapFree" /proc/meminfo; echo "fim"
}
trap cleanup EXIT; trap 'exit 130' INT TERM
[ -n "${DATA:-}" ] && sudo -n mount --bind "$DATA" "$P/gamedata/romfs/Data/data.unity3d"
sha256sum $W/infernax-nvn "$P/gamedata/romfs/Data/data.unity3d" >"$out/build.txt"
[ -d "${SAVESRC:-$W/save0}" ] && cp -r "${SAVESRC:-$W/save0}"/. "$out/save/"
sudo -n systemctl stop emulationstation; sleep 2
if [ "${SVC:-0}" = 1 ]; then for s in smbd nmbd es-status-daemon; do systemctl is-active -q $s && { sudo -n systemctl stop $s; stopped="$stopped $s"; }; done; fi
if [ -n "${ZRAM_MB:-}" ]; then
  sudo -n swapoff /dev/zram0; echo 1 | sudo -n tee /sys/block/zram0/reset >/dev/null
  echo $((ZRAM_MB*1048576)) | sudo -n tee /sys/block/zram0/disksize >/dev/null
  sudo -n mkswap /dev/zram0 >/dev/null; sudo -n swapon -p 5 /dev/zram0
fi
sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null
echo "svc_parados=$stopped zram=$(cat /sys/block/zram0/disksize) algo=$(cat /sys/block/zram0/comp_algorithm)"; free -m
cd $P
export DM_ROMFS=$P/gamedata/romfs DM_SPV_DIR=$P/nvn/spv DM_SAVE="$out/save" DM_VK_POOL=0 DM_AUDIO=1 DM_OPMODE=0
export DM_FRONT_SHOT="$out/shots" DM_CTL="$out/control"
export DM_KEYS=${DM_KEYS:-f300:A,f600:A}
for kv in ${EXTRA_ENV:-}; do export "$kv"; done
touch "$out/control"
setsid $W/infernax-nvn nvn/patched >"$out/run.log" 2>&1 </dev/null & p=$!
echo "t anon_kb file_kb swap_proc_kb memavail_kb swapused_kb zram_orig zram_compr temp gpu" >"$out/mem.log"
( t0=$(date +%s); while kill -0 $p 2>/dev/null; do
  t=$(( $(date +%s)-t0 ))
  a=$(awk -v w=$(awk '/VmSwap/{print $2}' /proc/$p/status 2>/dev/null) '{r=$2*4;sh=$3*4;print r-sh,sh,w}' /proc/$p/statm 2>/dev/null)
  m=$(awk '/MemAvailable/{v=$2}/SwapTotal/{t=$2}/SwapFree/{f=$2}END{print v,t-f}' /proc/meminfo)
  z=$(awk '{print $1,$3}' /sys/block/zram0/mm_stat)
  echo "$t $a $m $z $(cat /sys/class/thermal/thermal_zone0/temp) $(cat /sys/class/devfreq/ff400000.gpu/cur_freq)" >>"$out/mem.log"
  if ((t%10==0)); then touch "$out/shots/shot_now"; fi
  sleep 2; done ) & sam=$!
for ((s=2;s<=duration;s+=2)); do sleep 2; kill -0 $p 2>/dev/null || { echo "morreu em ~$s s"; break; }; done
sudo -n dmesg | grep -E "oom-killer|Killed process" | tail -3 >"$out/oom.txt"
free -m
