#!/bin/bash
# Roda no console: abre o jogo, espera, lê com gdb a string do nome do aparelho (app+0x70) e fecha.
sudo systemctl stop emulationstation; sleep 2
setsid nohup bash "/roms/ports/Rush Rally Origins.sh" > /tmp/peek.out 2>&1 < /dev/null &
sleep 30
P=$(pgrep -x rushrally)
BASE=$(grep -o 'carregada em 0x[0-9a-f]*' /roms/ports/rushrally/log.txt | awk '{print $3}')
echo "pid=$P base=$BASE"
sudo gdb -p $P -batch -nx \
  -ex "set \$g = *(long*)($BASE + 0xdb0830)" -ex "set \$app = *(long*)\$g" -ex 'p/x $app' \
  -ex 'x/s *(char**)($app + 0x70)' -ex 'x/8gx $app+0x60' \
  -ex "set \$g2 = *(long*)($BASE + 0xdb0860)" -ex 'p/x *(long*)$g2' 2>&1 | grep -v -E "^\[New|warning|^$" | tail -12
kill -TERM $P; sleep 3; pgrep -x rushrally && kill -KILL $(pgrep -x rushrally)
sudo systemctl start emulationstation; sleep 5; amixer -q sset Playback 30%
