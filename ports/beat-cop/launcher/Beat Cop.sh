#!/bin/bash
# Beat Cop - launcher dArkOS (Westonpack + crusty_glx_core4es). Original do pacote: BeatCop/BeatCop.sh.orig
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/BeatCop"
BOX64="$GAMEDIR/box64/box64"
GAME="$GAMEDIR/data/BeatCop.x86_64"
cd "$GAMEDIR/data"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
chmod +x "$BOX64" "$GAME" "$GAMEDIR/tools/gptokeyb"

weston_dir=/tmp/weston
weston_runtime="weston_pkg_0.2"
$ESUDO umount "$weston_dir" 2>/dev/null
$ESUDO mkdir -p "$weston_dir"
$ESUDO mount "$controlfolder/libs/${weston_runtime}.squashfs" "$weston_dir"

export XDG_CONFIG_HOME="$GAMEDIR/config"; mkdir -p "$XDG_CONFIG_HOME"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

$GAMEDIR/tools/gptokeyb $ESUDOKILL "BeatCop.x86_64" -c "$GAMEDIR/BeatCop.gptk" &
pm_platform_helper "$GAME" > /dev/null

$ESUDO env BOX64_LD_LIBRARY_PATH="$GAMEDIR/box64/x64" \
  BOX64_UNITY=1 BOX64_NOBANNER=1 BOX64_DYNAREC_BIGBLOCK=0 BOX64_DYNAREC_STRONGMEM=1 \
  MONO_ENV_OPTIONS="--gc=sgen" SteamAppId=0 HOME="$HOME" XDG_CONFIG_HOME="$XDG_CONFIG_HOME" \
  SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" \
  $weston_dir/westonwrap.sh headless noop kiosk crusty_glx_core4es \
  env "LD_LIBRARY_PATH=$GAMEDIR/libs.core4es:\$LD_LIBRARY_PATH" "$BOX64" "$GAME" -screen-fullscreen 1 -screen-width 640 -screen-height 480 -force-gfx-direct

$ESUDO $weston_dir/westonwrap.sh cleanup
$ESUDO umount "$weston_dir"
pm_finish
