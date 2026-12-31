#!/bin/bash
# PORTMASTER: hp1ss.zip, Harry Potter and the Sorcerers Stone.sh
# Harry Potter and the Sorcerer's Stone (Xbox, USA), native ARM64 recompilation. Port: doster00.
# The game is not included: put your own Xbox disc image (.iso) in ports/hp1ss/gamedata (README.md).

# EmulationStation closes while the game runs (frees memory) and comes back on exit, even if the game crashes.
# To keep it open, create an empty file named keepes in ports/hp1ss/.
SELF=$(readlink -f "$0")
if [ -z "${HP_DETACHED:-}" ] && [ ! -f "$(dirname "$SELF")/hp1ss/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="hp1ss-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E HP_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" /bin/bash "$SELF"
fi
if [ "${HP_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo -n systemctl stop emulationstation
fi

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi
source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="$(dirname "$SELF")/hp1ss"
cd "$GAMEDIR" || exit 1

# Menu: start the game, update the port (OTA), send the log. If it cannot open, the game starts as usual.
# Runs before the logs rotate, so "send log" carries the last run's log, not this empty one.
# To skip it, put "export HP_NOMENU=1" in ports/hp1ss/port.env. On a portrait panel the game's rotation (HP_ROT) is passed to the menu too.
if command -v python3 >/dev/null && [ -f menu/portmenu.py ] \
   && ! ( [ -f port.env ] && . ./port.env; [ -n "${HP_NOMENU:-}" ] ) 2>/dev/null; then
  PORTMENU_ROTATE=$( ( [ -f port.env ] && . ./port.env; echo "${HP_ROT:-}" ) 2>/dev/null ) \
  SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" \
    python3 "$GAMEDIR/menu/portmenu.py" "$GAMEDIR/menu/menu.json" "$SELF" > "$GAMEDIR/menu.txt" 2>&1
  case $? in
    3) pm_finish; exit 0 ;;
    4) exec /bin/bash "$SELF" ;;   # updated: run the new launcher
  esac
fi

mv -f log.1.txt log.2.txt 2>/dev/null; mv -f log.txt log.1.txt 2>/dev/null
> log.txt && exec > >(tee log.txt) 2>&1
echo "Harry Potter 1 @VERSION@: $CFW_NAME on $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}, RAM $(awk '/MemTotal/{t=$2}/MemAvailable/{a=$2}/SwapTotal/{s=$2}END{print int(t/1024)" MB, free "int(a/1024)" MB, swap "int(s/1024)" MB"}' /proc/meminfo)"

export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export HP_SHCACHE="$GAMEDIR/shcache.bin" MALLOC_ARENA_MAX=2 HP_STATLOG=10
[ -f port.env ] && source port.env

# First launch: copy the game's files out of the disc image (a few minutes, once). Shows its own progress and error screens.
if [ ! -f gamedata/assets/.ok ]; then
  PORTMENU_ROTATE="${HP_ROT:-}" python3 setup/setup.py "$GAMEDIR" || { echo "setup failed ($?)"; pm_finish; exit 1; }
fi

mkdir -p saves
chmod +x hp1ss 2>/dev/null
ulimit -c 0
pm_platform_helper "$GAMEDIR/hp1ss" 2>/dev/null
# Select + Start is handled by the game itself
./hp1ss gamedata/assets saves
echo "game exited ($?)"
pm_finish
