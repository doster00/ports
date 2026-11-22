#!/bin/bash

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

# Variables
GAMEDIR="/$directory/ports/swordsofditto"
GMLOADER_JSON="$GAMEDIR/gmloader.json"

# CD and set log
cd $GAMEDIR
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

# Exports
export LD_LIBRARY_PATH="/usr/lib:$GAMEDIR/lib:$LD_LIBRARY_PATH"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
$ESUDO chmod +x $GAMEDIR/gmloadernext.aarch64

# This port ships without any game files. The player supplies the APK and the
# OBB of their own copy of the Android version, and the first launch builds
# game.port from them (YYC runner from the APK, game data from the OBB).
build_game_port() {
	local apk obb tmp free_kb

	apk=$(find "$GAMEDIR/assets" -maxdepth 1 -iname '*.apk' | head -n 1)
	obb=$(find "$GAMEDIR/assets" -maxdepth 1 -iname '*.obb' | head -n 1)

	if [ -z "$apk" ] || [ -z "$obb" ]; then
		pm_message "Missing game files. Copy the APK and the OBB of The Swords of Ditto to ports/swordsofditto/assets and start again."
		return 1
	fi

	for tool in unzip zip; do
		if ! command -v "$tool" >/dev/null 2>&1; then
			pm_message "Required tool not found: $tool"
			return 1
		fi
	done

	# The unpacked data, the new game.port and the original files coexist for a while
	free_kb=$(df -k "$GAMEDIR" | awk 'NR==2 {print $4}')
	if [ "${free_kb:-0}" -lt 3500000 ]; then
		pm_message "Not enough free space. About 3.5 GB are needed for the first start."
		return 1
	fi

	tmp="$GAMEDIR/tmp"
	rm -rf "$tmp" "$GAMEDIR/game_new.port"
	mkdir -p "$tmp"

	echo "Preparing game files, this can take a while..."
	pm_message "Preparing game files, this can take a while..."

	if ! unzip -q -o "$obb" 'assets/*' -d "$tmp" || [ ! -f "$tmp/assets/game.droid" ]; then
		pm_message "The OBB file is invalid: assets/game.droid not found."
		rm -rf "$tmp"
		return 1
	fi

	if ! unzip -q -o "$apk" 'lib/arm64-v8a/libyoyo.so' -d "$tmp" || [ ! -f "$tmp/lib/arm64-v8a/libyoyo.so" ]; then
		pm_message "The APK is invalid: lib/arm64-v8a/libyoyo.so not found."
		rm -rf "$tmp"
		return 1
	fi

	# Store only, no compression, as the other GameMaker ports do
	if ! (cd "$tmp" && zip -q -r -0 "$GAMEDIR/game_new.port" lib assets); then
		pm_message "Failed to create game.port."
		rm -rf "$tmp" "$GAMEDIR/game_new.port"
		return 1
	fi

	mv "$GAMEDIR/game_new.port" "$GAMEDIR/game.port" || return 1

	# Only after success: drop the temporary data and the copies the player made
	rm -rf "$tmp"
	rm -f "$apk" "$obb"
	mkdir -p "$GAMEDIR/saves"
	return 0
}

if [ ! -f "$GAMEDIR/game.port" ]; then
	if ! build_game_port; then
		pm_finish
		exit 1
	fi
fi

# Assign configs and load the game
$GPTOKEYB "gmloadernext.aarch64" -c "swordsofditto.gptk" &
pm_platform_helper "$GAMEDIR/gmloadernext.aarch64"
./gmloadernext.aarch64 -c "$GMLOADER_JSON"

# Cleanup
pm_finish
