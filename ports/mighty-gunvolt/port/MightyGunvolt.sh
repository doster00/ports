#!/bin/bash
# PORTMASTER: mightygunvolt.zip, MightyGunvolt.sh
# Mighty Gunvolt (Switch, engine Ice da Inti Creates, NVN + glslc), runtime NVN -> GLES 3.2 (base NextOS T2, GPL3). Port: doster00.
# Os dados vêm da cópia do usuário (ports/mightygunvolt/data) e nunca são distribuídos.

# O ES fecha durante o jogo e volta ao sair, mesmo com queda. Arquivo vazio "keepes" em ports/mightygunvolt o mantém aberto.
SELF=$(readlink -f "$0")
if [ -z "${PORT_DETACHED:-}" ] && [ ! -f "$(dirname "$SELF")/mightygunvolt/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="mightygunvolt-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/bash \"$(dirname "$SELF")/mightygunvolt/session.sh\" stop" \
    -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E PORT_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" /bin/bash "$SELF"
fi
if [ "${PORT_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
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

GAMEDIR="/$directory/ports/mightygunvolt"
cd "$GAMEDIR" || exit 1
mkdir -p "$GAMEDIR/saves" "$GAMEDIR/shader-cache"

# Menu: iniciar, atualizar o port, enviar o log. Antes de girar os logs. Se ele não abrir, o jogo começa como sempre.
# Para pular: "export MGV_NOMENU=1" em ports/mightygunvolt/port.env.
if command -v python3 >/dev/null && [ -f "$GAMEDIR/menu/portmenu.py" ] && ! ( . ./port.env; [ -n "${MGV_NOMENU:-}" ] ) 2>/dev/null; then
  SDL_GAMECONTROLLERCONFIG="${sdl_controllerconfig:-}" CFW_NAME="${CFW_NAME:-}" CFW_VERSION="${CFW_VERSION:-}" DEVICE_NAME="${DEVICE_NAME:-}" \
    python3 "$GAMEDIR/menu/portmenu.py" "$GAMEDIR/menu/menu.json" "$SELF" > "$GAMEDIR/menu.txt" 2>&1
  case $? in
    3) pm_finish; exit 0 ;;
    4) exec /bin/bash "$SELF" ;;   # atualizado: roda o launcher novo
  esac
fi

mv -f "$GAMEDIR/log.txt" "$GAMEDIR/log.prev.txt" 2>/dev/null
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "Mighty Gunvolt $(cat "$GAMEDIR/VERSION" 2>/dev/null): $CFW_NAME on $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

if [ ! -f "$GAMEDIR/data/main.text.seg" ] || [ ! -f "$GAMEDIR/data/romfs.section" ] || [ ! -f "$GAMEDIR/bin/mgv-nx" ]; then
  pm_message "Mighty Gunvolt: faltam os dados do jogo em ports/mightygunvolt/data (veja o LEIAME)."
  sleep 6; pm_finish; exit 1
fi
$ESUDO chmod +x "$GAMEDIR/bin/mgv-nx" 2>/dev/null

[ -n "${sdl_controllerconfig:-}" ] && export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
W=${DISPLAY_WIDTH:-640}; H=${DISPLAY_HEIGHT:-480}
export AGG_DISPLAY_W=$W AGG_DISPLAY_H=$H XX_ASPECT=preserve
export T2_DISPLAY_BACKEND=sdl MEGAMAN_PROBE_SECONDS=0 T2_IMAGE_FILE_MAP=1 SDL_NO_SIGNAL_HANDLERS=1
export T2_SAVE_DIR="$GAMEDIR/saves" T2_MEMORY_FLOOR_MIB=0 T2_SETTINGS_PATH="$GAMEDIR/NEXTOSSETTINGS.txt"
export BC_GLES3=1 T2_TEXTURE_BUDGET_MIB=384
export COTM_UNIFORM_PROGRAM_CACHE=1 COTM_TEXTURE_PARAMETER_CACHE=1 COTM_FBO_REBIND_SKIP=1
export COTM_COUNTER_CPU_TIME=1 T2_READBACK_OFF=2 T2_LAZY_MESH=0
export BC_DIAG=0 BC_SHADER_DUMP=0 BC_CAPTURE_FIRST=0 EW_QUIET=1 COTM_RUN_ID=$(( $(date +%s) % 100000000 ))
export EW_SHADER_CACHE="$GAMEDIR/shader-cache"
# Tela com lado maior acima de 720 pontos: alvos grandes na resolução nativa do jogo (sem a redução para 640x360).
[ $(( W > H ? W : H )) -gt 720 ] && export ZERO_RENDER_SCALE=${ZERO_RENDER_SCALE:-0}
source "$GAMEDIR/defaults.env"
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"
unset LD_PRELOAD
ulimit -c 0
rm -rf "$GAMEDIR"/data/nvn-video-* "$GAMEDIR"/data/nvn-frame-ppm-* "$GAMEDIR"/data/nvn-zero-shader-* "$GAMEDIR"/data/nvn-mgv-*

$ESUDO bash "$GAMEDIR/session.sh" start
cd "$GAMEDIR/data"
"$GAMEDIR/bin/mgv-nx" &
PID=$!
command -v python3 >/dev/null && [ -f "$GAMEDIR/exitwatch.py" ] && $ESUDO python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR/data" terminator2d-ne mgv-nx &
wait $PID
echo "PORT_EXIT=$?"
$ESUDO bash "$GAMEDIR/session.sh" stop
pm_finish
