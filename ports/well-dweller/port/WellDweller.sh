#!/bin/bash
# Well Dweller (Android build, com.welldweller.port) on dArkOS - RG52 Mini.
# Put WellDweller.sh and the welldweller/ folder in /roms/ports/, the APK in /roms/ports/welldweller/.
# Status: NOT tested on a device yet (see README.md).

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd)/welldweller"
cd "$DIR" || exit 1
exec > "$DIR/log.txt" 2>&1
echo "== $(date)"

# First run: unpack the loader, the game module and romfs/ from the APK
if [ ! -f lib/libwelldweller_loader.so ] || [ ! -f romfs/game.win ]; then
  printf "\033c" > /dev/tty1 2>/dev/null
  echo "Well Dweller: preparing the game files (first run only)..." > /dev/tty1 2>/dev/null
  bash ./setup.sh || { echo "setup failed"; exit 1; }
fi

[ -x ./wdloader ] || { echo "wdloader missing: build it (tools/build-on-device.sh)"; exit 1; }

export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0

sudo perfmax performance 2>/dev/null
./wdloader -c wd.cfg
rc=$?
sudo perfnorm 2>/dev/null
echo "== wdloader exit $rc"
printf "\033c" > /dev/tty1 2>/dev/null
