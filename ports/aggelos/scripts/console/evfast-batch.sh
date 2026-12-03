#!/bin/bash
# Uso (no R36S): evfast-batch.sh "2 0 1 0 1" [binário]  — roda a vila da floresta (cópia do save) com AGG_EVFAST=modo,
# mede XX_FPS por ~30 s depois de 67 s, guarda run.log em /tmp/evf-<modo>-<hora>.log. Para o ES uma vez e religa (Playback 30%).
P=/roms/ports/aggelos
SAVE=${EVF_SAVE:-/tmp/agg-flush.NfX95m}
BIN=${2:-$P/bin/aggelos-nx}
pid=
finish() {
  [ -n "$pid" ] && { kill -TERM "$pid" 2>/dev/null; sleep 2; kill -KILL "$pid" 2>/dev/null; }
  sudo systemctl start emulationstation
  sleep 4
  amixer -q sset Playback 30%
  echo "=== FIM $(date +%T) ES religado"
}
trap finish EXIT
sudo systemctl stop emulationstation
sleep 2
for m in $1; do
  d=$(mktemp -d /tmp/agg-evf.XXXXXX)
  cp -p $SAVE/* "$d/"
  cd $P/data
  env T2_DISPLAY_BACKEND=sdl MEGAMAN_PROBE_SECONDS=150 T2_IMAGE_FILE_MAP=1 SDL_NO_SIGNAL_HANDLERS=1 T2_SAVE_DIR="$d" \
      T2_MEMORY_FLOOR_MIB=48 AW_RELEASE=1 AGG_FLUSH_EVERY=16 AGG_DISPLAY_W=1280 AGG_DISPLAY_H=720 XX_RENDER_W=1280 \
      XX_RENDER_H=720 XX_ASPECT=preserve AGG_EVFAST=$m AGG_EVFAST_STATS=1 $EVF_ENV "$BIN" >"$d/run.log" 2>&1 &
  pid=$!
  sudo python3 $P/inject.py "40:start 46:b 53:b 60:b" >"$d/input.log" 2>&1 &
  sleep 70
  echo "=== AGG_EVFAST=$m $(date +%T) pid=$pid vivo=$(kill -0 $pid 2>/dev/null && echo s || echo n)"
  sudo python3 /tmp/agg-count-0312.py "$pid" 2>&1 | head -4
  sudo perf stat -e cycles,instructions,r17 -t $pid -- sleep 20 2>&1 | grep -E "cycles|instructions|r17"
  sleep 10
  grep -E "AGG_EVFAST (mode|skip)|STOP|AGG_PREFETCH" "$d/run.log" | head -5
  grep -E "XX_FPS" "$d/run.log" | tail -12 | cut -c1-120
  grep -E "AGG_EVFAST frame|AGG_EVFAST tc" "$d/run.log" | tail -4 | cut -c1-260
  grep -c AGG_EVFAST_MISMATCH "$d/run.log"; grep AGG_EVFAST_MISMATCH "$d/run.log" | head -5
  kill -TERM $pid; sleep 2; kill -KILL $pid 2>/dev/null; wait $pid 2>/dev/null; pid=
  cp "$d/run.log" /tmp/evf-$m-$(date +%H%M%S).log
  sleep 2
done
