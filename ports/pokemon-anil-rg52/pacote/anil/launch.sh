#!/bin/bash
PORT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 1
if [ "${ANIL_DISPLAY_LOCK_HELD:-0}" != 1 ]; then
 exec 9>/tmp/ports-android-display.lock
 flock -n 9 || exit 3
fi
cd "$PORT_DIR/game" || exit 1
exec >launch.log 2>&1
controlfolder=/opt/system/Tools/PortMaster
[ -d "$controlfolder" ] || controlfolder=/roms/tools/PortMaster
if [ -f "$controlfolder/control.txt" ]; then
 source "$controlfolder/control.txt"
 declare -F get_controls >/dev/null && get_controls
fi
cd "$PORT_DIR/game" || exit 1
mkdir -p "$PORT_DIR/userdata/data" "$PORT_DIR/userdata/config"
source "$PORT_DIR/memory.sh"
anil_memory_start
GAME_PID= WATCH_PID= OLD_GOVERNOR= GOVERNOR_CHANGED=0
GOVERNOR=/sys/devices/system/cpu/cpufreq/policy0/scaling_governor
finish() {
 status=$?; trap - EXIT
 [ -z "$WATCH_PID" ] || kill "$WATCH_PID" 2>/dev/null || true
 if [ -n "$GAME_PID" ] && kill -0 "$GAME_PID" 2>/dev/null; then
  kill -TERM "$GAME_PID" 2>/dev/null; wait "$GAME_PID" 2>/dev/null
 fi
 unset LD_PRELOAD LD_LIBRARY_PATH
 if [ "$GOVERNOR_CHANGED" = 1 ]; then printf '%s\n' "$OLD_GOVERNOR" | sudo -n tee "$GOVERNOR" >/dev/null 2>&1 || true; fi
 anil_memory_stop
 command -v pm_finish >/dev/null 2>&1 && pm_finish
 exit "$status"
}
trap finish EXIT
trap 'exit 143' TERM INT
if [ -r "$GOVERNOR" ]; then
 OLD_GOVERNOR=$(cat "$GOVERNOR")
 if [ "$OLD_GOVERNOR" != performance ] && grep -qw performance /sys/devices/system/cpu/cpufreq/policy0/scaling_available_governors; then
  if printf 'performance\n' | sudo -n tee "$GOVERNOR" >/dev/null 2>&1; then GOVERNOR_CHANGED=1; fi
 fi
fi
# Native ARM runtime and the system's matching ARM graphics/audio libraries.
export LD_LIBRARY_PATH="$PORT_DIR/runtime:/usr/local/lib/arm-linux-gnueabihf:/usr/lib/arm-linux-gnueabihf:/lib/arm-linux-gnueabihf"
export SDL_VIDEODRIVER=kmsdrm SDL_AUDIODRIVER=alsa ALSOFT_DRIVERS=alsa
if [ -r /usr/local/lib/arm-linux-gnueabihf/libEGL.so.1 ]; then
 export SDL_VIDEO_EGL_DRIVER=/usr/local/lib/arm-linux-gnueabihf/libEGL.so.1
 export SDL_VIDEO_GL_DRIVER=/usr/local/lib/arm-linux-gnueabihf/libGLESv2.so.2
fi
export SDL_GAMECONTROLLERCONFIG_FILE="$controlfolder/gamecontrollerdb.txt"
[ -z "${sdl_controllerconfig:-}" ] || export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export XDG_DATA_HOME="$PORT_DIR/userdata/data" XDG_CONFIG_HOME="$PORT_DIR/userdata/config"
export MALLOC_ARENA_MAX=2
unset MKXPZ_SDL_DEBUG
# rg52rot.so: em painel retrato (RG52 Mini 720x1280) o SDL2 embutido no mkxp-z não gira a imagem;
# o rg52rot informa o painel como paisagem e desenha o quadro girado. Em painel paisagem não faz nada.
# RG52ROT=0 desliga. RG52ROT_DIR aceita só 90 ou 270 (sem sinal); 270 é o sentido certo no RG52 Mini.
export RG52ROT_DIR="${RG52ROT_DIR:-270}"
ROT=; [ -r "$PORT_DIR/runtime/rg52rot.so" ] && ROT="$PORT_DIR/runtime/rg52rot.so "
if [ -r "$PORT_DIR/runtime/libfrontera_gles.so" ]; then
 LD_PRELOAD="${ROT}$PORT_DIR/runtime/libfrontera_gles.so" "$PORT_DIR/runtime/mkxp-z" & GAME_PID=$!
elif [ -n "$ROT" ]; then
 LD_PRELOAD="${ROT% }" "$PORT_DIR/runtime/mkxp-z" & GAME_PID=$!
else
 "$PORT_DIR/runtime/mkxp-z" & GAME_PID=$!
fi
"$PORT_DIR/runtime/exitwatch" "$GAME_PID" & WATCH_PID=$!
wait "$GAME_PID"; status=$?
echo "[anil/exit] status=$status"
exit "$status"
