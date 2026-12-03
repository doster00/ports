#!/bin/bash
# Roda no console: ./run-test.sh <segundos> [capturas em segundos separadas por vírgula]
# Para o ES, lança o port, captura a tela, coleta estado das threads, mata o jogo, religa o ES e deixa o volume em 30% (pedido do doster00, 01/12; VOL=n muda).
# CAP=kms (RK3562, kmsgrab) ou CAP=req (R36S etc.: pede ao loader via /tmp/rrshot.req). GDB=1: bt de todas as threads no fim.
DUR=${1:-40}
SHOTS=${2:-15,30}
CAP=${CAP:-req}
OUT=/tmp/rrtest
rm -rf $OUT; mkdir -p $OUT; chmod 777 $OUT
rm -f /tmp/rrshot.req
sudo systemctl stop emulationstation
sleep 2
setsid nohup bash "/roms/ports/Rush Rally Origins.sh" > $OUT/launcher.out 2>&1 < /dev/null &
T0=$(date +%s)
threads() {
  local P=$1 f=$2
  for t in /proc/$P/task/*; do
    printf '%s %s %s %s\n' "${t##*/}" "$(cat $t/comm)" "$(awk '{print $3}' $t/stat)" "$(cat $t/wchan 2>/dev/null)"
  done > $f
}
IFS=, read -ra S <<< "$SHOTS"
for s in "${S[@]}"; do
  while [ $(( $(date +%s) - T0 )) -lt $s ]; do sleep 1; done
  P=$(pgrep -x rushrally)
  if [ -n "$P" ]; then
    grep -E 'VmRSS|Threads' /proc/$P/status | tr '\n' ' ' > $OUT/mem-$s.txt
    free -m | awk '/Mem|Swap/{print $1,$3,$7}' | tr '\n' ' ' >> $OUT/mem-$s.txt
    threads $P $OUT/thr-$s.txt
  fi
  if [ "$CAP" = kms ]; then
    sudo ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 -f rawvideo -pix_fmt rgb24 $OUT/shot-$s.rgb
    sudo chmod 644 $OUT/shot-$s.rgb 2>/dev/null
  else
    echo $s > /tmp/rrshot.req
  fi
  echo "captura $s s: pid=${P:-morto}"
done
sleep 2; rm -f /tmp/rrshot.req
while [ $(( $(date +%s) - T0 )) -lt $DUR ] && pgrep -x rushrally > /dev/null; do sleep 1; done
P=$(pgrep -x rushrally)
if [ -n "$P" ]; then
  threads $P $OUT/thr-fim.txt
  if [ "$GDB" = 1 ]; then
    sudo timeout 60 gdb -p $P -batch -nx -ex 'set pagination off' -ex 'info sharedlibrary' -ex 'thread apply all bt 25' -ex 'thread apply all p/x $x19' -ex 'thread apply all x/8fw $x19+440' -ex 'thread apply all x/2gx $x19+392' > $OUT/gdb.txt 2>&1
    sudo cat /proc/$P/maps > $OUT/maps.txt
  fi
  kill -TERM $P; sleep 3
  pgrep -x rushrally > /dev/null && kill -KILL $(pgrep -x rushrally)
  echo "jogo encerrado pelo teste"
else
  echo "jogo terminou sozinho"
fi
cp /roms/ports/rushrally/log.txt $OUT/log.txt 2>/dev/null
sudo chmod -R a+r $OUT
sudo systemctl start emulationstation
sleep 3; amixer -q sset Playback ${VOL:-30}% 2>/dev/null || amixer -q sset Master ${VOL:-30}%
sleep 4; amixer -q sset Playback ${VOL:-30}% 2>/dev/null || amixer -q sset Master ${VOL:-30}%
echo fim
