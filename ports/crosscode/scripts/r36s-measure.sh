#!/bin/bash
# Measurement matrix on the console, detached from SSH and self-restoring.
#   r36s-measure.sh start "<phase>:<mode> ..."     phase = title | map name; mode = clean | calls | native | context | verify | long (no captures)
#   suffixes: +soft = pmjs software canvas instead of GLES; +fight = combat with 4 enemies
#   r36s-measure.sh wait                           returns when the unit has finished
# EmulationStation comes back through ExecStopPost even on crash, OOM or timeout.
# CC_MUTE silences the engine's own mixer; the console volume is not touched.
P=/roms/ports/crosscode
OUT=$P/test-results
UNIT=crosscode-test
case ${1:-} in
  start)
    sudo rm -rf "$OUT"; mkdir -p "$OUT"
    exec sudo systemd-run --unit=$UNIT --collect --uid=ark --gid=ark \
      -p SupplementaryGroups="video render input audio" -p RuntimeMaxSec=1500 -p TimeoutStopSec=20 \
      -p ExecStartPre="+/bin/systemctl stop emulationstation" \
      -p ExecStopPost="+/bin/systemctl start emulationstation" \
      -p Environment=HOME=/home/ark /bin/bash $P/r36s-measure.sh run "$2" ;;
  wait)
    while systemctl is-active -q $UNIT || [ "$(systemctl show -p ActiveState --value $UNIT)" = activating ]; do sleep 2; done
    exit 0 ;;
  run) ;;
  *) echo "usage: $0 start|wait"; exit 2 ;;
esac

cd "$P" || exit 1
export LD_LIBRARY_PATH=$P/runtime/lib XDG_RUNTIME_DIR=/run/user/1000 CC_MUTE=1
export CC_GL_ADDON=$P/ccgl.node
sample() {
  while :; do
    worker=$(pgrep -f '[s]ession.cjs' | tail -1)
    echo "$(date +%T) $(awk '/MemAvailable|SwapFree/{printf "%s%d ",$1,$2/1024}' /proc/meminfo)" \
      "swapped=$(awk '/VmSwap/{print int($2/1024)}' "/proc/${worker:-0}/status" 2>/dev/null)" \
      "temp=$(cat /sys/class/thermal/thermal_zone0/temp) cpu=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)"
    sleep 3
  done
}
for item in $2; do
  phase=${item%%:*} mode=${item##*:} name=${item//[:.+\/]/-}
  dir=$OUT/$name; mkdir -p "$dir"
  export CC_MEASURE=5 CC_EXIT_TITLE=18 CC_MAP= CC_NULL= CC_MEASURE_CALLS= CC_SHOTS= CC_VERIFY= CC_COMBAT= CC_GL=
  case $mode in *+soft*) CC_GL=0;; esac
  case $mode in *+fight*) CC_COMBAT=4 CC_EXIT_TITLE=33;; esac
  mode=${mode%%+*}
  [ "$phase" = title ] || CC_MAP=$phase
  case $mode in calls) CC_MEASURE_CALLS=1;; native|context) CC_NULL=$mode;; clean) CC_SHOTS=15;; verify) CC_VERIFY=1 CC_SHOTS=4,10,16;; long) CC_EXIT_TITLE=43;; esac
  sample >"$dir/system.log" & sampler=$!
  rm -rf "$dir/save"; mkdir -p "$dir/save"
  timeout -k 10 300 "$P/runtime/bin/node" "$P/runtime/share/pmjs/runner/cli.cjs" \
    --addon "$P/runtime/lib/pmjs_native.node" --game-root "$P/gamedata/assets" \
    --bootstrap "$P/bootstrap.js" --save-root "$dir/save" --title CrossCode \
    --width 568 --height 320 --asset-preparation off >"$dir/log.txt" 2>&1
  echo "$name exit=$?" >>"$OUT/summary.txt"
  kill $sampler
  # If the phase never appeared the following modes would fail the same way.
  grep -q "phase .* reached" "$dir/log.txt" || { echo "stopped: $name did not reach its phase" >>"$OUT/summary.txt"; break; }
done
echo finished >>"$OUT/summary.txt"
