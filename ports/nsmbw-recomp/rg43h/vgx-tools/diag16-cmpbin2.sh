#!/bin/bash
# Derivado de cmpbin2.sh: mesmo titulo de 100 s e perf stat aos 55-75 s.
# Acrescenta preservacao de cada rodada, ambiente instalado e telemetria.
set -eu
G=/roms/ports/nsmbw
ROOT=$G/diag16/ab-$(date +%Y%m%d-%H%M%S)
mkdir -p "$ROOT"
cleanup() {
 sudo -n perfnorm >/dev/null 2>&1 || true
 sudo -n systemctl start emulationstation
 amixer -q sset Playback 0%
 sleep 3
 amixer -q sset Playback 0%
}
trap cleanup EXIT
set -a
source "$G/port.env"
set +a
round=0
for spec in "$@"; do
 round=$((round+1))
 b=${spec%%:*}; extra=""; [ "$spec" = "$b" ] || extra=${spec#*:}
 D=$ROOT/$round
 mkdir -p "$D"
 sudo -n systemctl stop emulationstation
 sudo -n perfnorm >/dev/null 2>&1 || true
 while :; do
  t=$(cat /sys/class/thermal/thermal_zone0/temp)
  [ "$t" -lt 62000 ] && break
  echo "cool round=$round temp=$t"
  sleep 15
 done
 echo "START round=$round $spec temp=$t"
 printf 'spec=%s\ninitial_mC=%s\n' "$spec" "$t" > "$D/config.txt"
 md5sum "$G/$b" "$G/port.env" >> "$D/config.txt"
 (
  while ! pid=$(pidof -s "$b"); do sleep 1; done
  sudo -n env TARGET_PID=$pid python3 /tmp/diag16-sample.py > "$D/threads.jsonl" &
  sample=$!
  sleep 55
  sudo -n perf stat -p "$pid" -x, -o "$D/stat.csv" -e cycles:u,instructions:u,r01:u,r17:u -- sleep 20 2> "$D/stat-errors.txt" || true
  wait "$sample" || true
 ) &
 collector=$!
 NSMBW_BIN=$b /tmp/vgxrunb.sh 100 NSMBW_NO_REVERB=1 NSMBW_NO_MENU_PATCH=1 $extra > "$D/runner.txt" 2>&1
 wait "$collector"
 cp /tmp/vgxrun.log "$D/game.log"
 bash /tmp/r36rates3.sh --log "$D/game.log" | tee "$D/rate.txt"
 echo "END round=$round temp=$(cat /sys/class/thermal/thermal_zone0/temp)"
done
echo "DONE $ROOT"
