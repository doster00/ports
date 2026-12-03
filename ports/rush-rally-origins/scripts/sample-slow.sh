#!/bin/bash
# Roda no console: amostra as pilhas das threads do jogo durante a abertura lenta.
sudo systemctl stop emulationstation; sleep 2
setsid nohup bash "/roms/ports/Rush Rally Origins.sh" > /tmp/peek.out 2>&1 < /dev/null &
for t in 20 35 50; do
  sleep $([ $t = 20 ] && echo 20 || echo 13)
  P=$(pgrep -x rushrally)
  echo "=== $t s"; top -H -b -n1 -p $P | sed -n 8,14p
  sudo timeout 40 gdb -p $P -batch -nx -ex 'thread apply all bt 12' 2>/dev/null | grep -E "^Thread|^#" | grep -v -E "libc.so|kernel_" | head -60
done
grep -o 'carregada em 0x[0-9a-f]*' /roms/ports/rushrally/log.txt
kill -TERM $(pgrep -x rushrally); sleep 3; pgrep -x rushrally && kill -KILL $(pgrep -x rushrally)
sudo systemctl start emulationstation; sleep 5; amixer -q sset Playback 30%
