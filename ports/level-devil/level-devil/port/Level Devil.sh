#!/bin/bash
# Level Devil (Defold): roda os dados do jogo no motor Defold para Linux ARM64, sobre o Weston do PortMaster (X11 + EGL).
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

GAMEDIR="/$directory/ports/leveldevil"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "Level Devil port: $CFW_NAME on $DEVICE_NAME, $DISPLAY_WIDTH x $DISPLAY_HEIGHT"

for f in dmengine game.projectc game.arci game.arcd game.dmanifest; do
  [ -f "$GAMEDIR/$f" ] || { pm_message "Falta $f em ports/leveldevil."; sleep 5; pm_finish; exit 1; }
done

# Weston do PortMaster (traz Xwayland, libX11/libXext/libXi e o modo crusty_x11egl para apps X11 + EGL)
weston_dir=/tmp/weston
weston_runtime="weston_pkg_0.2"
if [ ! -f "$controlfolder/libs/${weston_runtime}.squashfs" ]; then
  pm_message "Falta a runtime $weston_runtime no PortMaster. Instale pelo PortMaster (Runtimes)."
  sleep 6; pm_finish; exit 1
fi
$ESUDO mkdir -p "$weston_dir"
$ESUDO umount "$weston_dir" 2>/dev/null
$ESUDO mount "$controlfolder/libs/${weston_runtime}.squashfs" "$weston_dir"
case "${LD_GFX:-}" in virgl|zink|*mesa*)   # modos Mesa: precisam da runtime mesa em /tmp/mesa
  $ESUDO mkdir -p /tmp/mesa; $ESUDO umount /tmp/mesa 2>/dev/null
  $ESUDO mount "$controlfolder/libs/mesa_pkg_0.1.squashfs" /tmp/mesa ;;
esac

export HOME="$GAMEDIR/home"; mkdir -p "$HOME"
export XDG_DATA_HOME="$GAMEDIR/home/.local/share"; mkdir -p "$XDG_DATA_HOME"
chmod +x "$GAMEDIR/dmengine"

[ -f "$GAMEDIR/leveldevil.gptk" ] && { $GPTOKEYB "dmengine" -c "$GAMEDIR/leveldevil.gptk" & }
pm_platform_helper "$GAMEDIR/dmengine" >/dev/null 2>&1

$ESUDO env crustydebug=${CRUSTY_DBG:-} EGLFIX_LOG=${EGLFIX_LOG:-} EGLFIX_FORCE=${EGLFIX_FORCE:-} WRAPPED_PRELOAD="$GAMEDIR/lib/eglfix.so" WRAPPED_LIBRARY_PATH="$GAMEDIR/lib:$LD_LIBRARY_PATH" HOME="$HOME" XDG_DATA_HOME="$XDG_DATA_HOME" \
  $weston_dir/westonwrap.sh headless noop kiosk ${LD_GFX:-crusty_x11egl} \
  ./dmengine --config=graphics.opengl_core_profile_hint=0 --config=graphics.opengl_version_hint=30 "$GAMEDIR/game.projectc"

$ESUDO $weston_dir/westonwrap.sh cleanup
$ESUDO umount "$weston_dir" 2>/dev/null
$ESUDO umount /tmp/mesa 2>/dev/null
pm_finish
