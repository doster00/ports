#!/bin/bash
# Teste 1 do BALL x PIT no R36S (copiar para /tmp no aparelho e rodar com bash).
# Pré-requisito: /roms/ports/"BALL x PIT.sh" e /roms/ports/ballxpit/ (do dist/ballxpit-port.zip) + o APK dentro de ballxpit/.
# Para o ES, roda launch.sh com limite, registra memória, liga o marcador "shots" (kmsgrab não captura no R36S),
# coleta logs em $OUT e religa o ES com volume 0. A primeira abertura extrai ~1,3 GB: use LIMIT maior (ex.: 1200).
set -u
P=/roms/ports/ballxpit
OUT=/tmp/bxp-teste1
LIMIT=${LIMIT:-600}
rm -rf "$OUT"; mkdir -p "$OUT"
df -h /roms >"$OUT/df.txt"
touch "$P/shots"
sudo systemctl stop emulationstation
sleep 2
cd "$P"
setsid bash ./launch.sh >"$OUT/launch-stdout.log" 2>&1 </dev/null &
LP=$!
echo "launch pid $LP limite ${LIMIT}s" >"$OUT/run.log"
t=0
while [ $t -lt $LIMIT ]; do
  kill -0 $LP 2>/dev/null || { echo "launch saiu em ${t}s" >>"$OUT/run.log"; break; }
  gp=$(pgrep -x unity6-gles3 | head -1)
  rss=; [ -n "$gp" ] && rss=$(awk '/VmRSS/{print $2}' /proc/$gp/status 2>/dev/null)
  echo "$t s pid=${gp:-} rss_kb=${rss:-} $(awk '/MemAvailable|SwapFree/{printf "%s=%s ",$1,$2}' /proc/meminfo) temp=$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)" >>"$OUT/mem.log"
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
rm -f "$P/shots"
dmesg | tail -40 >"$OUT/dmesg-tail.txt"
sudo systemctl start emulationstation
sleep 6
amixer -q sset Playback 0% 2>/dev/null || amixer -q sset Master 0%
sleep 4
amixer -q sset Playback 0% 2>/dev/null || amixer -q sset Master 0%
echo concluido >>"$OUT/run.log"
