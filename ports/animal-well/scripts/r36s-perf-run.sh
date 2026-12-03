#!/bin/bash
# Rodada isolada e limitada; restaura ES/volume mesmo em erro. Não toca o port do menu.
set -eu
label=${1:?rotulo}; duration=${2:-180}
[[ $label =~ ^[a-zA-Z0-9_-]+$ ]] || exit 2
cd "$HOME/aw-switch"
if pgrep -x '0x1001 main thr' >/dev/null; then echo 'Jogo já está aberto'; exit 3; fi
out="$HOME/aw-switch/results/$label"
mkdir -p "$out/dump" "$out/save" "$out/cache"
exec >"$out/runner.log" 2>&1
p=; es=$(systemctl is-active emulationstation || true)
cleanup() {
  if [ -n "$p" ] && kill -0 "$p" 2>/dev/null; then
    kill -TERM "$p" 2>/dev/null || true
    sleep 3
    kill -KILL "$p" 2>/dev/null || true
    wait "$p" 2>/dev/null || true
  fi
  if [ "$es" = active ]; then
    amixer -q sset Playback 30% || true
    sudo -n systemctl start emulationstation
    amixer -q sset Playback 30% || true
  fi
}
trap cleanup EXIT
trap 'exit 130' INT TERM
sha256sum ./dmhost-final-scale >"$out/build.txt"
printf 'final_div=%s\nicd=%s\nspv=%s\n' "${DM_AW_FINAL_DIV:-1}" "${VK_ICD_FILENAMES:-default}" "${DM_SPV_DIR:-$HOME/aw-switch/spv}" >>"$out/build.txt"
sudo -n systemctl stop emulationstation
sleep 2
export DM_AUDIO=1 DM_VK_POOL=0 DM_SAVE="$out/save" DM_PIPELINE_CACHE="$out/cache/pipeline.cache" DM_DUMP_DIR="$out/dump" DM_CTL="$out/control"
export DM_SPV_DIR=${DM_SPV_DIR:-$HOME/aw-switch/spv}
export DM_KEYS=${DM_KEYS:-f180:A,f360:A,f540:A,f720:A,f900:A}
touch "$out/control"
setsid ./dmhost-final-scale patched >"$out/run.log" 2>&1 </dev/null & p=$!
for ((s=5;s<=duration;s+=5)); do
  sleep 5
  kill -0 "$p" 2>/dev/null || break
  printf '%s ' "$s" >>"$out/resources.log"
  awk '/VmRSS|VmSwap/{printf "%s=%s ",$1,$2}' "/proc/$p/status" >>"$out/resources.log"
  tr '\n' ' ' </sys/class/thermal/thermal_zone0/temp >>"$out/resources.log"
  cat /sys/class/devfreq/ff400000.gpu/cur_freq >>"$out/resources.log"
  if ((s%30==0)); then printf 'shot %s/shot-%s.png\n' "$out" "$s" >>"$out/control"; fi
  if ((s==duration-30)); then touch "$out/prof_now"; fi
done
