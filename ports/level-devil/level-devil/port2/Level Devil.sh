#!/bin/bash
# Level Devil (Defold): os dados do jogo rodam no motor Defold de Linux ARM64, como cliente Wayland de um
# Weston que desenha pela GPU do aparelho (runtime weston_pkg_0.2 do PortMaster). Sem Xwayland e sem crusty.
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
echo "[leveldevil] $CFW_NAME em $DEVICE_NAME, ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

for f in dmengine game.projectc game.arci game.arcd game.dmanifest lib/ldext.so prelude.lua; do
  [ -f "$GAMEDIR/$f" ] || { pm_message "Falta $f em ports/leveldevil."; sleep 5; pm_finish; exit 1; }
done
if [ ! -f "$controlfolder/libs/weston_pkg_0.2.squashfs" ]; then
  pm_message "Falta a runtime weston_pkg_0.2 no PortMaster (instale em Runtimes)."
  sleep 6; pm_finish; exit 1
fi
chmod +x "$GAMEDIR/dmengine"

# controle -> teclado e mouse (o jogo aceita teclado; os menus aceitam clique)
$GPTOKEYB "dmengine" -c "$GAMEDIR/leveldevil.gptk" &
pm_platform_helper "$GAMEDIR/dmengine" >/dev/null 2>&1

$ESUDO env LD_DEBUGLOG="${LD_DEBUGLOG:-}" LDEXT_CAPTURE="${LDEXT_CAPTURE:-}" LEVELDEVIL_VIDEO="${LEVELDEVIL_VIDEO:-}" bash "$GAMEDIR/run.sh" "$controlfolder/libs/weston_pkg_0.2.squashfs"

pm_finish
