#!/bin/bash
set -eu
G=/roms/ports/nsmbw
D=$G/diag16/baseline-$(date +%Y%m%d-%H%M%S)
mkdir -p "$D"
cleanup() {
  sudo -n perfnorm >/dev/null 2>&1 || true
  sudo -n systemctl start emulationstation
  amixer -q sset Playback 0%
  sleep 3
  amixer -q sset Playback 0%
}
trap cleanup EXIT
sudo -n systemctl stop emulationstation
sudo -n perfnorm >/dev/null 2>&1 || true
while [ "$(cat /sys/class/thermal/thermal_zone0/temp)" -ge 60000 ]; do
  echo "cool $(cat /sys/class/thermal/thermal_zone0/temp)"
  sleep 15
done
echo "START $D temp=$(cat /sys/class/thermal/thermal_zone0/temp)"
md5sum "$G/WiiCompiled.vgx" "$G/port.env" > "$D/hashes.txt"
(
  while ! pid=$(pidof -s WiiCompiled.vgx); do sleep 1; done
  sudo -n env TARGET_PID=$pid python3 /tmp/diag16-sample.py > "$D/threads.jsonl" &
  sampler=$!
  sleep 55
  sudo -n perf record -e cycles:u -F 199 --call-graph fp -p "$pid" -o "$D/perf.data" -- sleep 20 > "$D/perf-record.txt" 2>&1
  wait "$sampler" || true
) &
collector=$!
# Ambiente instalado, acrescido somente dos contadores de render.
set -a
source "$G/port.env"
set +a
NSMBW_BIN=WiiCompiled.vgx /tmp/vgxrunb.sh 100 NSMBW_NO_REVERB=1 NSMBW_NO_MENU_PATCH=1 GXV_BE_PROF=10
wait "$collector"
cp /tmp/vgxrun.log "$D/game.log"
sudo -n chmod 644 "$D/perf.data"
perf report -i "$D/perf.data" --stdio --no-children --sort pid,dso,symbol -g none > "$D/perf-report.txt" 2> "$D/perf-report-errors.txt"
perf script -G -i "$D/perf.data" -F tid,period,ip,sym,dso > "$D/perf-samples.txt" 2>/dev/null
bash /tmp/r36rates3.sh --log "$D/game.log"
echo "DONE $D"
