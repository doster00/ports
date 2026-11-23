#!/bin/bash
# etgbench.sh NOME [ARQUIVO_ENV] [ARQUIVO_OPCOES]
# Mede o Enter the Gungeon: titulo -> A (PLAY) -> Breach parado. Resultado em /roms/ports/etgbench/NOME.*
N=$1; ENVF=$2; OPT=$3
G=/roms/ports/enterthegungeon
OUT=/roms/ports/etgbench; mkdir -p "$OUT"
vol0() { amixer -q sset Playback 0 2>/dev/null; amixer -q sset Master 0 2>/dev/null; }
vol0
[ -n "$OPT" ] && cp -f "$OPT" "$G/data/external/SlotA.options"
rm -f "$G"/shot-*.ppm "$G/shot.req" "$G/input.req"
sudo systemctl stop emulationstation; sleep 3
sudo perfmax performance "/roms/ports/Enter the Gungeon.sh" </dev/null >/dev/null 2>&1
echo "temp inicio $(cat /sys/class/thermal/thermal_zone0/temp)" > "$OUT/$N.info"
(
  [ -n "$ENVF" ] && { set -a; . "$ENVF"; set +a; }
  cd /roms/ports && bash "/roms/ports/Enter the Gungeon.sh"
) </dev/null >"$OUT/$N.launch" 2>&1 &
req() { echo "$1" > "$G/.in.tmp"; mv "$G/.in.tmp" "$G/input.req"; }
sleep 55; touch "$G/shot.req"; sleep 3
req "0:a 9:a 13:a"
sleep 25; touch "$G/shot.req"
sleep 45; touch "$G/shot.req"
sleep 30; touch "$G/shot.req"
sleep 5
free -m >> "$OUT/$N.info"
echo "temp fim $(cat /sys/class/thermal/thermal_zone0/temp)" >> "$OUT/$N.info"
pkill -f ua_host; sleep 6; pkill -9 -f ua_host; sleep 2
cp -f "$G/log.txt" "$OUT/$N.log"
i=0; for s in "$G"/shot-*.ppm; do [ -f "$s" ] && mv "$s" "$OUT/$N-$(basename "$s")"; done
sudo perfnorm </dev/null >/dev/null 2>&1
sudo systemctl start emulationstation; vol0; sleep 8; vol0
echo FIM >> "$OUT/$N.info"
