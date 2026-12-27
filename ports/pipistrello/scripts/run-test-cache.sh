#!/bin/bash
# Teste cronometrado Pipistrello no RG43H, ES restaurado pelo próprio script.
# Uso: run-test.sh <tag> <run_id> <collect 0|1> [timeout_s]
set -u
TAG="${1:-t1}"; RUN_ID="${2:-2001}"; COLLECT="${3:-1}"; TIMEOUT_S="${4:-120}"
GD="/roms/ports/pipistrello"; REP="$GD/reports"; mkdir -p "$REP" "$GD/saves"
LOG="$REP/test-$TAG.log"; RSSLOG="$REP/rss-$TAG.log"
echo "TEST $TAG run_id=$RUN_ID collect=$COLLECT timeout=$TIMEOUT_S start $(date)" | tee "$LOG"
cleanup() {
  kill "$SAMPID" 2>/dev/null; pkill -x pipistrello-nx 2>/dev/null; pkill -x terminator2d-ne 2>/dev/null; sleep 1
  sudo -n systemctl start emulationstation.service 2>/dev/null || systemctl start emulationstation.service 2>/dev/null || true
  echo "TEST $TAG end $(date) ES=$(systemctl is-active emulationstation.service 2>/dev/null)" | tee -a "$LOG"
}
trap cleanup EXIT TERM INT
sudo -n systemctl stop emulationstation.service 2>/dev/null || systemctl stop emulationstation.service 2>/dev/null || true
sleep 2
export AGG_DISPLAY_W=1280 AGG_DISPLAY_H=720 XX_ASPECT=preserve
export XX_RENDER_W=1024 XX_RENDER_H=576
export T2_DISPLAY_BACKEND=sdl MEGAMAN_PROBE_SECONDS=0 T2_IMAGE_FILE_MAP=1 SDL_NO_SIGNAL_HANDLERS=1
export T2_SAVE_DIR="$GD/saves" T2_MEMORY_FLOOR_MIB=${PIPI_TEST_FLOOR:-0}
unset AW_RELEASE
export BC_DIAG=1 BC_SHADER_DUMP=1 COTM_RUN_ID="$RUN_ID" BC_GLES3=1
export BC_CAPTURE_FIRST="${BC_CAPTURE_FIRST:-5}"
[ -n "${BC_CAPTURE_EVERY:-}" ] && export BC_CAPTURE_EVERY
if [ "$COLLECT" = "1" ]; then export BC_SHADER_COLLECT=1; else unset BC_SHADER_COLLECT; fi
export COTM_UNIFORM_PROGRAM_CACHE=${PIPI_TEST_UNIFORM:-1} COTM_TEXTURE_PARAMETER_CACHE=${PIPI_TEST_TEXTURE:-1}
export COTM_FBO_REBIND_SKIP=${PIPI_TEST_FBO:-1} COTM_COUNTER_CPU_TIME=1 T2_READBACK_OFF=2 T2_LAZY_MESH=0
export XX_PROF=1 T2_TEXTURE_BUDGET_MIB=1024
[ -f "$GD/port.env" ] && source "$GD/port.env"
unset LD_PRELOAD; ulimit -c 0
rm -f "$GD/data/nvn-zero-shader-control-$RUN_ID-"*.bin "$GD/data/nvn-zero-shader-code-$RUN_ID-"*.bin
( peak=0; hwm=0; memmin=99999999
  while true; do
    pid=$(pgrep -x pipistrello-nx | head -1); [ -z "$pid" ] && pid=$(pgrep -x terminator2d-ne | head -1)
    rss=0
    if [ -n "$pid" ] && [ -r "/proc/$pid/status" ]; then
      rss=$(awk '/VmRSS/{print $2}' "/proc/$pid/status"); cur=$(awk '/VmHWM/{print $2}' "/proc/$pid/status")
      [ -n "$rss" ] && [ "$rss" -gt "$peak" ] && peak=$rss
      [ -n "$cur" ] && [ "$cur" -gt "$hwm" ] && hwm=$cur
    fi
    ma=$(awk '/MemAvailable/{print $2}' /proc/meminfo)
    [ -n "$ma" ] && [ "$ma" -lt "$memmin" ] && memmin=$ma
    echo "$(date +%s) rss_kb=${rss:-0} peak_kb=$peak hwm_kb=$hwm memavail_min_kb=$memmin" >> "$RSSLOG"; sleep 1
  done ) &
SAMPID=$!
cd "$GD/data"
timeout -k 5 "$TIMEOUT_S" "$GD/bin/pipistrello-nx" >> "$LOG" 2>&1
PORT_EXIT=$?
sudo -n systemctl start emulationstation.service 2>/dev/null || systemctl start emulationstation.service 2>/dev/null || true
kill "$SAMPID" 2>/dev/null; sleep 1
echo "PORT_EXIT=$PORT_EXIT" >> "$LOG"
echo "RSS_PEAK_KB=$(grep -o 'peak_kb=[0-9]*' "$RSSLOG" | tail -1 | cut -d= -f2)" >> "$LOG"
echo "MEMAVAIL_MIN_KB=$(grep -o 'memavail_min_kb=[0-9]*' "$RSSLOG" | tail -1 | cut -d= -f2)" >> "$LOG"
echo "DUMPS $(ls "$GD/data/nvn-zero-shader-"*"$RUN_ID"*.bin 2>/dev/null | wc -l)" >> "$LOG"
echo "ES=$(systemctl is-active emulationstation.service 2>/dev/null)" >> "$LOG"
grep -E "BOOTSTRAP|NVN_|ZERO_SHADER|STOP|PORT_EXIT|RSS_PEAK|MEMAVAIL|DUMPS|ES=|XX_PROF|fps" "$LOG" | tail -50
