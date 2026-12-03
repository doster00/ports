#!/bin/bash
# Teste 1 do 9 Kings no RG43H: roda launch.sh com limite de tempo, mede memória, captura tela. Religa o ES no fim.
set -u
P=/roms/ports/9kings
OUT=/tmp/9k-teste1
LIMIT=${LIMIT:-420}
rm -rf "$OUT"; mkdir -p "$OUT"
sudo systemctl stop emulationstation
sleep 2
cd "$P"
setsid bash ./launch.sh >"$OUT/launch-stdout.log" 2>&1 </dev/null &
LP=$!
echo "launch pid $LP" >"$OUT/run.log"
t=0; shot=0
while [ $t -lt $LIMIT ]; do
  kill -0 $LP 2>/dev/null || { echo "launch saiu em ${t}s" >>"$OUT/run.log"; break; }
  gp=$(pgrep -x unity6-gles3 | head -1)
  rss=; [ -n "$gp" ] && rss=$(awk '/VmRSS/{print $2}' /proc/$gp/status 2>/dev/null)
  echo "$t s pid=${gp:-} rss_kb=${rss:-} $(awk '/MemAvailable|SwapFree/{printf "%s=%s ",$1,$2}' /proc/meminfo)" >>"$OUT/mem.log"
  if [ -n "$gp" ] && [ $((t % 30)) -eq 0 ]; then
    shot=$((shot+1))
    sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 -f rawvideo -pix_fmt rgb24 "$OUT/shot-$t.rgb" 2>>"$OUT/ffmpeg.log"
  fi
  sleep 5; t=$((t+5))
done
echo "fim t=$t" >>"$OUT/run.log"
if kill -0 $LP 2>/dev/null; then
  kill -TERM -$LP 2>/dev/null; sleep 4
  for p in $(pgrep -x unity6-gles3); do kill -KILL $p; done
  kill -KILL -$LP 2>/dev/null
fi
sleep 2
cp "$P/launch.log" "$P/setup.log" "$OUT/" 2>/dev/null
cp -r "$P/reports" "$OUT/reports" 2>/dev/null
sudo perfnorm 2>/dev/null
sudo systemctl start emulationstation
sleep 6
amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30%
sleep 4
amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30%
echo concluido >>"$OUT/run.log"
