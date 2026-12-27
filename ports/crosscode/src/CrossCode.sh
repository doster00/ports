#!/bin/bash
# PORTMASTER: crosscode.zip, CrossCode.sh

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

GAMEDIR="/$directory/ports/crosscode"
cd "$GAMEDIR" || exit 1
mv -f log.txt log.prev.txt 2>/dev/null
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "CrossCode: $CFW_NAME on $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

# The player's own copy: the "assets" folder of the PC game goes in gamedata/.
if [ ! -f "$GAMEDIR/gamedata/assets/js/game.compiled.js" ]; then
  pm_message "CrossCode: copy the assets folder of your PC game to ports/crosscode/gamedata/"
  sleep 8
  pm_finish
  exit 1
fi

mkdir -p "$GAMEDIR/saves"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1
export CC_GL_ADDON="$GAMEDIR/ccgl.node"
# Aspect: ASPECT=auto (default) detects the screen; ASPECT=4:3 or 16:9 in
# port.env forces one. 4:3 viewport is 427x320 (fills 640x480, less
# horizontal view, no distortion); 16:9 is the original 568x320 with bars.
ASPECT=auto
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"
if [ "$ASPECT" != "4:3" ] && [ "$ASPECT" != "16:9" ]; then
  # Raw resolution: PortMaster DISPLAY_* first, then framebuffer, then DRM.
  RAW_W=""; RAW_H=""; SRC=""
  if [ -n "${CC_FAKE_DISPLAY:-}" ]; then
    RAW_W=${CC_FAKE_DISPLAY%x*}; RAW_H=${CC_FAKE_DISPLAY#*x}; SRC="CC_FAKE_DISPLAY"
  elif [ -n "${DISPLAY_WIDTH:-}" ] && [ -n "${DISPLAY_HEIGHT:-}" ]; then
    RAW_W=$DISPLAY_WIDTH; RAW_H=$DISPLAY_HEIGHT; SRC="PortMaster DISPLAY"
  elif [ -r /sys/class/graphics/fb0/virtual_size ]; then
    RAW_W=$(cut -d, -f1 /sys/class/graphics/fb0/virtual_size)
    RAW_H=$(cut -d, -f2 /sys/class/graphics/fb0/virtual_size); SRC="fb0 virtual_size"
  else
    for m in /sys/class/drm/card*-*/modes; do
      [ -r "$m" ] || continue
      RES=$(head -1 "$m" | sed 's/p.*//')
      RAW_W=${RES%x*}; RAW_H=${RES#*x}; SRC="DRM $m"; break
    done
  fi
  # Rotation trap: some panels report portrait (e.g. 720x1280) but are
  # physically landscape, rotated. These handhelds are landscape devices,
  # so normalize to effective landscape before deciding: 720x1280 rotated
  # is really 1280x720 = 16:9, never portrait/4:3.
  EFF_W=$RAW_W; EFF_H=$RAW_H; ROTATED=no
  case "$RAW_W$RAW_H" in *[!0-9]*|"") EFF_W=640; EFF_H=480; SRC="fallback";; esac
  if [ "$EFF_H" -gt "$EFF_W" ]; then EFF_W=$RAW_H; EFF_H=$RAW_W; ROTATED=yes; fi
  FB_ROTATE=$(cat /sys/class/graphics/fbcon/rotate 2>/dev/null || echo "?")
  # Ratio threshold midway (geometric) between 4:3 (1.333) and 16:9 (1.778).
  # 640x480/1024x768/720x720 -> 4:3; 854x480/960x544/1280x720 -> 16:9.
  if [ $((EFF_W * 100)) -ge $((EFF_H * 154)) ]; then ASPECT=16:9; else ASPECT=4:3; fi
  echo "CrossCode display raw=${RAW_W}x${RAW_H} ($SRC) fbcon_rotate=$FB_ROTATE effective=${EFF_W}x${EFF_H} rotated=$ROTATED -> aspect=$ASPECT (auto)"
fi
if [ "$ASPECT" = "4:3" ]; then GAME_WIDTH=427; else GAME_WIDTH=568; fi
export CC_ASPECT="$ASPECT"
echo "CrossCode aspect=$ASPECT width=$GAME_WIDTH"
# Performance governors while playing (no quality change); restored on exit.
CPU_GOV_FILES="/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor /sys/devices/system/cpu/cpu1/cpufreq/scaling_governor /sys/devices/system/cpu/cpu2/cpufreq/scaling_governor /sys/devices/system/cpu/cpu3/cpufreq/scaling_governor"
GPU_GOV_FILE="/sys/class/devfreq/ff400000.gpu/governor"
ORIG_CPU_GOV=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)
ORIG_GPU_GOV=$(cat "$GPU_GOV_FILE" 2>/dev/null)
restore_governors() {
  [ -n "$ORIG_CPU_GOV" ] && for f in $CPU_GOV_FILES; do echo "$ORIG_CPU_GOV" | $ESUDO tee "$f" >/dev/null 2>&1; done
  [ -n "$ORIG_GPU_GOV" ] && echo "$ORIG_GPU_GOV" | $ESUDO tee "$GPU_GOV_FILE" >/dev/null 2>&1
}
trap restore_governors EXIT
for f in $CPU_GOV_FILES; do echo performance | $ESUDO tee "$f" >/dev/null 2>&1; done
echo performance | $ESUDO tee "$GPU_GOV_FILE" >/dev/null 2>&1
NODE="$GAMEDIR/runtime/bin/node"
$ESUDO chmod +x "$NODE"

# SELECT+START is handled inside the game (boot.js), so it closes normally.
pm_platform_helper "$NODE"
LD_LIBRARY_PATH="$GAMEDIR/runtime/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  "$NODE" "$GAMEDIR/runtime/share/pmjs/runner/cli.cjs" \
  --addon "$GAMEDIR/runtime/lib/pmjs_native.node" --game-root "$GAMEDIR/gamedata/assets" \
  --bootstrap "$GAMEDIR/bootstrap.js" --save-root "$GAMEDIR/saves" --title CrossCode \
  --width $GAME_WIDTH --height 320 --asset-preparation off
echo "game exited ($?)"

pm_finish
