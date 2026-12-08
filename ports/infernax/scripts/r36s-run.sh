#!/bin/bash
# Rodada isolada do Infernax no R36S; restaura ES/volume mesmo em erro.
# uso: r36s-run.sh <rotulo> <segundos>  (env: DATA=<bundle alternativo>, VK_ICD_FILENAMES, DM_KEYS ...)
set -eu
label=${1:?rotulo}; duration=${2:-120}
[[ $label =~ ^[a-zA-Z0-9_-]+$ ]] || exit 2
P=/roms/ports/infernax
W=$HOME/infx
out=$W/results/$label
mkdir -p "$out/save" "$out/shots"
exec >"$out/runner.log" 2>&1
p=; es=$(systemctl is-active emulationstation || true)
cleanup() {
  if [ -n "$p" ] && kill -0 "$p" 2>/dev/null; then kill -TERM "$p" || true; sleep 3; kill -KILL "$p" 2>/dev/null || true; fi
  mountpoint -q "$P/gamedata/romfs/Data/data.unity3d" 2>/dev/null && sudo -n umount "$P/gamedata/romfs/Data/data.unity3d" || true
  if [ "$es" = active ]; then sudo -n systemctl start emulationstation; sleep 2; amixer -q sset Playback 30% || true; fi
}
trap cleanup EXIT; trap 'exit 130' INT TERM
if [ -n "${DATA:-}" ]; then sudo -n mount --bind "$DATA" "$P/gamedata/romfs/Data/data.unity3d"; fi
sha256sum $W/infernax-nvn "$P/gamedata/romfs/Data/data.unity3d" >"$out/build.txt"
printf 'icd=%s gpu=%s\n' "${VK_ICD_FILENAMES:-default}" "$(cat /sys/class/devfreq/ff400000.gpu/max_freq)" >>"$out/build.txt"
[ -d $W/save0 ] && cp -r $W/save0/. "$out/save/" || true
sudo -n systemctl stop emulationstation || true; sleep 2
cd $P
export DM_ROMFS=$P/gamedata/romfs DM_SPV_DIR=$P/nvn/spv DM_SAVE="$out/save" DM_VK_POOL=0 DM_AUDIO=1 DM_OPMODE=0
export DM_FRONT_SHOT="$out/shots" DM_CTL="$out/control"
export DM_KEYS=${DM_KEYS:-f300:A,f600:A,f900:A,f1200:A,f1500:A,f1800:A}
touch "$out/control"
setsid $W/infernax-nvn nvn/patched >"$out/run.log" 2>&1 </dev/null & p=$!
for ((s=5;s<=duration;s+=5)); do
  sleep 5
  kill -0 "$p" 2>/dev/null || { echo "morreu em $s"; break; }
  printf '%s ' "$s" >>"$out/resources.log"
  awk '/VmRSS|VmSwap/{printf "%s=%s ",$1,$2}' "/proc/$p/status" >>"$out/resources.log"
  tr '\n' ' ' </sys/class/thermal/thermal_zone0/temp >>"$out/resources.log"
  cat /sys/class/devfreq/ff400000.gpu/cur_freq >>"$out/resources.log"
  if ((s%30==0)); then touch "$out/shots/shot_now"; fi
done
free -m >>"$out/runner.log"
