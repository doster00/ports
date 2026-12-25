#!/bin/bash
# PORTMASTER: kynseed.zip, Kynseed.sh
# Kynseed (GOG, Windows build) on Mono, with MonoGame rebuilt for OpenGL ES 3. Port: doster00.
# The game is not included: put your own copy in ports/kynseed/gamedata (README.md).

# EmulationStation closes while the game runs (frees memory) and comes back on exit, even if the game crashes.
# To keep it open, create an empty file named keepes in ports/kynseed/.
SELF=$(readlink -f "$0")
if [ -z "${KYN_DETACHED:-}" ] && [ ! -f "$(dirname "$SELF")/kynseed/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="kynseed-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E KYN_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" /bin/bash "$SELF"
fi
if [ "${KYN_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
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

GAMEDIR="/$directory/ports/kynseed"
GD="$GAMEDIR/gamedata"
cd "$GAMEDIR" || exit 1

# Menu: start the game, update the port, send the log. If it cannot open, the game starts as usual.
# To skip it, put "export KYN_NOMENU=1" in ports/kynseed/port.env.
if command -v python3 >/dev/null && ! ( . ./port.env; [ -n "${KYN_NOMENU:-}" ] ) 2>/dev/null; then
  PORTMENU_ROTATE=$( ( . ./port.env; echo "${KYN_ROTATE:-}" ) 2>/dev/null ) SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" \
    python3 "$GAMEDIR/menu/portmenu.py" "$GAMEDIR/menu/menu.json" "$SELF" > "$GAMEDIR/menu.txt" 2>&1
  case $? in
    3) pm_finish; exit 0 ;;
    4) exec /bin/bash "$SELF" ;;   # updated: run the new launcher
  esac
fi

mv -f "$GAMEDIR/log.1.txt" "$GAMEDIR/log.2.txt" 2>/dev/null
mv -f "$GAMEDIR/log.txt" "$GAMEDIR/log.1.txt" 2>/dev/null
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "Kynseed: $CFW_NAME on $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}, RAM $(awk '/MemTotal/{t=$2}/MemAvailable/{a=$2}/SwapTotal/{s=$2}END{print int(t/1024)" MB, free "int(a/1024)" MB, swap "int(s/1024)" MB"}' /proc/meminfo)"

# Mono 6.12, PortMaster's runtime
runtime="mono-6.12.0.122-aarch64"
monodir=/tmp/kynseed-mono
if [ ! -f "$controlfolder/libs/${runtime}.squashfs" ]; then
  if [ ! -f "$controlfolder/harbourmaster" ]; then
    pm_message "This port requires the latest PortMaster to run, please go to https://portmaster.games/ for more info."
    sleep 5; pm_finish; exit 1
  fi
  $ESUDO $controlfolder/harbourmaster --quiet --no-check runtime_check "${runtime}.squashfs"
fi
if [ ! -f "$controlfolder/libs/${runtime}.squashfs" ]; then
  echo "ERROR: the runtime ${runtime} is not installed and could not be downloaded"
  pm_message "Kynseed needs the ${runtime} runtime. Turn Wi-Fi on and launch again, or install it in PortMaster."
  sleep 8; pm_finish; exit 1
fi
$ESUDO mkdir -p "$monodir"
$ESUDO umount "$monodir" 2>/dev/null
$ESUDO mount "$controlfolder/libs/${runtime}.squashfs" "$monodir"
if [ ! -x "$monodir/bin/mono" ]; then
  echo "ERROR: could not open ${runtime}.squashfs ($(stat -c %s "$controlfolder/libs/${runtime}.squashfs") bytes): incomplete download?"
  pm_message "The ${runtime} runtime is damaged. Delete it from PortMaster/libs and launch again with Wi-Fi on."
  sleep 8; $ESUDO umount "$monodir" 2>/dev/null; pm_finish; exit 1
fi
export MONO_PATH="$monodir/lib/mono/4.5:$monodir/lib/mono/4.5/Facades" MONO_CFG_DIR="$monodir/etc"
export controlfolder GAMEDIR GD monodir ESUDO

# First launch, or the port was updated: prepares your copy of the game
if ! bash "$GAMEDIR/tools/patchscript" check; then
  export PATCHER_FILE="$GAMEDIR/tools/patchscript" PATCHER_GAME="Kynseed" PATCHER_TIME="2 to 5 minutes, once"
  chmod +x "$PATCHER_FILE"
  if [ -f "$controlfolder/utils/patcher.txt" ]; then
    source "$controlfolder/utils/patcher.txt"; cd "$GAMEDIR"
  else
    pm_message "Kynseed: preparing the game, please wait"; bash "$PATCHER_FILE"
  fi
  if ! bash "$GAMEDIR/tools/patchscript" check; then
    pm_message "Kynseed is not ready: put your GOG installer (or the installed game) in ports/kynseed/gamedata and launch again. Details in ports/kynseed/setup.txt"
    sleep 8; $ESUDO umount "$monodir"; pm_finish; exit 1
  fi
fi

export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export TMPDIR=/tmp KYN_ROOT="$GD" KYN_STAT=1
# Memory: textures and sounds in RAM (MB); the rest is reloaded from the card when needed
RAM=$(awk '/MemTotal/{print int($2/1024)}' /proc/meminfo)
if [ "$RAM" -lt 1100 ]; then export KYN_TEX_MB=170 KYN_SFX_MB=16; else export KYN_TEX_MB=320 KYN_SFX_MB=48; fi
export MONO_GC_PARAMS="major=marksweep-conc,nursery-size=16m"
export MALLOC_ARENA_MAX=2 MALLOC_TRIM_THRESHOLD_=131072 MALLOC_MMAP_THRESHOLD_=131072
# Mesa (Panfrost) systems: keep the driver's LLVM apart from the one inside Mono (kynnative.c). libmali does not need it.
for f in /usr/lib/aarch64-linux-gnu/libEGL.so.1 /usr/lib64/libEGL.so.1 /usr/lib/libEGL.so.1; do
  [ -e "$f" ] || continue
  case "$(readlink -f "$f")" in *[Mm]ali*) ;; *) export KYN_DEEPBIND=1 ;; esac
  echo "EGL: $(readlink -f "$f")"; break
done
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"

# Select + Start closes the game. exitwatch reads the buttons from the kernel: gptokeyb2 does not see them on the R36S.
if command -v python3 >/dev/null; then
  python3 "$GAMEDIR/tools/exitwatch.py" "$GD" mono mono-sgen &
  EXITWATCH=$!
else
  $GPTOKEYB2 "mono" -c "$GAMEDIR/kynseed.ini" &
fi
pm_platform_helper "$monodir/bin/mono"
ulimit -c 0
cd "$GD"; rm -f Error.txt
env LD_LIBRARY_PATH="$GAMEDIR/native:$monodir/lib:$LD_LIBRARY_PATH" LD_PRELOAD="$GAMEDIR/native/libkynnative.so" \
  "$monodir/bin/mono" --ffast-math -O=all Kynseed.exe
echo "game exited ($?)"
[ -n "${EXITWATCH:-}" ] && kill "$EXITWATCH" 2>/dev/null
[ -f Error.txt ] && { echo "--- Error.txt"; head -c 6000 Error.txt; }
cd "$GAMEDIR"
$ESUDO umount "$monodir"
pm_finish
