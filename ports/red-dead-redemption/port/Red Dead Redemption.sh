#!/bin/bash
# Red Dead Redemption (Android build, com.netflix.NGP.Kamo) on dArkOS - made for the RG52 Mini (RK3562, 2 GB).
# RG43V/RG43H Pro with 1 GB: tried with the memory settings learned on Hades, no promise it runs.
# RK3326 (R36S): not supported.
# Put this file and the rdr/ folder in /roms/ports/, the game's rdr.apks in /roms/ports/rdr/gamedata/.
# Everything the game writes (saves, settings, logs) stays in /roms/ports/rdr/.
# Select+Start: quit.

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$PATH
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd)/rdr"
cd "$DIR" || exit 1
LOG="$DIR/log.txt"
say() { printf "\033c" > /dev/tty1 2>/dev/null; echo "$*" > /dev/tty1 2>/dev/null; }

# ---- the device
RAM_MB=$(awk '/MemTotal/ {print int($2/1024)}' /proc/meminfo)
LOWMEM=0; [ "${RAM_MB:-2048}" -lt 1500 ] && LOWMEM=1
RK3326=0; grep -qa 'rk3326' /proc/device-tree/compatible 2>/dev/null && RK3326=1
MODE_WH=""
for c in /sys/class/drm/card*-DSI-*/; do
  [ "$(cat "$c/status" 2>/dev/null)" = connected ] && { MODE_WH=$(head -1 "$c/modes" 2>/dev/null); break; }
done
{
  echo "[rdr] $(date '+%F %T') $(tr -d '\0' < /proc/device-tree/model 2>/dev/null)"
  echo "[rdr] RAM ${RAM_MB} MB, panel ${MODE_WH:-?}, RK3326=$RK3326, glibc $(ldd --version 2>/dev/null | head -1 | awk '{print $NF}')"
} > "$LOG"
if [ $RK3326 = 1 ]; then
  say "Red Dead Redemption nao roda neste console (RK3326). Feito para o RG52 Mini."; sleep 6; exit 1
fi

# ---- first time: prepare from the player's .apks (and again if it changed)
APKS=$(ls -1 gamedata/*.apks 2>/dev/null | head -n1)
if [ -z "$APKS" ]; then
  say "Coloque o rdr.apks em $DIR/gamedata/ e abra de novo."; sleep 8; exit 1
fi
WANT="$(stat -c %s "$APKS") $(basename "$APKS")"
if [ "$(cat .setup-ok 2>/dev/null)" != "$WANT" ] || [ ! -f lib/librdr.so ] || [ ! -f assets.idx ]; then
  say "Preparando o jogo a partir do seu rdr.apks (alguns minutos)..."
  sudo chmod 666 /dev/tty1 2>/dev/null
  if ! bash ./setup.sh "$APKS" >> "$LOG" 2>&1; then
    tail -3 "$LOG" > /dev/tty1 2>/dev/null; sleep 10; exit 1
  fi
fi
chmod +x ./rdloader 2>/dev/null
[ -x ./rdloader ] || { say "Falta o rdloader nesta pasta (o port ainda nao foi compilado)."; sleep 8; exit 1; }

# ---- settings for this device: rd-run.cfg = rd.cfg + these lines (later keys win)
cp rd.cfg rd-run.cfg
if [ $LOWMEM = 1 ]; then
  # Hades on the RG43V: GPU memory in small blocks; drawn smaller through the loader (16:9 at 80%)
  PW=${MODE_WH%x*}; PH=${MODE_WH#*x}; [ "${PW:-0}" -lt "${PH:-0}" ] && PW=$PH
  W=$(( ${PW:-1024} * 8 / 10 / 8 * 8 )); H=$(( W * 9 / 16 / 2 * 2 ))
  printf 'vkblock=32\nwsi=fake\nwidth=%s\nheight=%s\n' "$W" "$H" >> rd-run.cfg
fi

# ---- run (1 GB: without EmulationStation, ~120 MB more for the game)
ES_STOPPED=0
if [ $LOWMEM = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo systemctl stop emulationstation && ES_STOPPED=1
fi
printf "\033c" > /dev/tty1 2>/dev/null
SDL_GAMECONTROLLERCONFIG_FILE=/opt/inttools/gamecontrollerdb.txt ./rdloader -c rd-run.cfg >> "$LOG" 2>&1
RC=$?
echo "[rdr] exit $RC" >> "$LOG"
[ $ES_STOPPED = 1 ] && sudo systemctl start emulationstation
printf "\033c" > /dev/tty1 2>/dev/null
exit 0
