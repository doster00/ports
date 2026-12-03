#!/bin/bash
# Need for Speed: Carbon (original Xbox), recompiled for the R36S (RK3326, dArkOS).
# Quit: hold SELECT + START for 1.5 seconds.

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
if [ -f "$SCRIPT_DIR/nfsc-carbon/NFSC" ]; then
    GAMEDIR="$SCRIPT_DIR/nfsc-carbon"
elif [ -f "/home/ark/nfsc-carbon/NFSC" ]; then
    GAMEDIR="/home/ark/nfsc-carbon"
else
    GAMEDIR="$SCRIPT_DIR/nfsc-carbon"
fi
cd "$GAMEDIR" || exit 1
exec > "$GAMEDIR/launcher.log" 2>&1
echo "start $(date)"

show() {
    local tty=/dev/tty1
    sudo -n chmod 666 "$tty" 2>/dev/null
    printf '\033c\n\n  Need for Speed: Carbon\n\n%b\n' "$1" > "$tty" 2>/dev/null
    echo "message: $1"
    sleep 10
    printf '\033c' > "$tty" 2>/dev/null
}

shopt -s nullglob nocaseglob
game=(assets/*.iso assets/default.xbe)
shopt -u nullglob nocaseglob
if [ ${#game[@]} -eq 0 ]; then
    show "  Jogo nao encontrado.\n\n  Coloque a ISO do Need for Speed: Carbon (Xbox, versao USA)\n  na pasta:\n\n    $GAMEDIR/assets/"
    exit 1
fi
chmod +x ./NFSC 2>/dev/null

for pm in /opt/system/Tools/PortMaster /opt/tools/PortMaster "$HOME/.local/share/PortMaster" /roms/ports/PortMaster; do
    if [ -f "$pm/control.txt" ]; then
        source "$pm/control.txt" 2>/dev/null
        [ -n "${CFW_NAME:-}" ] && [ -f "$pm/mod_${CFW_NAME}.txt" ] && source "$pm/mod_${CFW_NAME}.txt" 2>/dev/null
        command -v get_controls >/dev/null 2>&1 && get_controls 2>/dev/null
        break
    fi
done
if [ -n "${sdl_controllerconfig:-}" ]; then
    # RG43H/RG43V: PortMaster mapeia SELECT como back E guide (b8); o jogo ve Back+Guide e
    # SELECT+START nao fecha. Mantem so como back.
    back_btn=$(printf '%s' "$sdl_controllerconfig" | grep -o 'back:b[0-9]*' | head -1 | cut -d: -f2)
    [ -n "$back_btn" ] && sdl_controllerconfig=$(printf '%s' "$sdl_controllerconfig" | sed "s/guide:$back_btn,//")
    export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
fi

# Optional external graphics menu. Never change the game's controller mapping.
# 0 = start, 10 = cancel, any other code = unavailable (original launch path).
if [ "${NFSC_SKIP_MENU:-0}" != 1 ]; then
    menu_code=20
    if command -v python3 >/dev/null 2>&1 && [ -f "$GAMEDIR/carbon_menu.py" ]; then
        python3 -B "$GAMEDIR/carbon_menu.py"
        menu_code=$?
    fi
    case "$menu_code" in
        0) echo "graphics menu: start" ;;
        10) echo "graphics menu: exit"; exit 0 ;;
        *) echo "graphics menu unavailable ($menu_code), starting original game"
           show "  Menu grafico indisponivel neste firmware.\n\n  Iniciando o jogo com as configuracoes salvas." ;;
    esac
fi

# RK3562 (Mali-G52, RG43H/RG43V/RG52): libmali tem X11+Wayland+GBM e eglGetDisplay(gbm) sem
# plataforma devolve EGL_NO_DISPLAY (0x3000). libs/libEGL.so.1 pede a plataforma GBM. O R36S nao precisa.
if grep -q "G52" /sys/class/misc/mali0/device/gpuinfo 2>/dev/null && [ -f "$GAMEDIR/libs/libEGL.so.1" ]; then
    export LD_LIBRARY_PATH="$GAMEDIR/libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    echo "eglfix: libs/libEGL.so.1 (Mali-G52)"
fi

CPU_GOV=/sys/devices/system/cpu/cpufreq/policy0/scaling_governor
[ -f "$CPU_GOV" ] || CPU_GOV=/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
GPU_DEV=$(ls -d /sys/class/devfreq/*gpu* 2>/dev/null | head -1)
cpu_saved=$(cat "$CPU_GOV" 2>/dev/null)
gpu_saved=$(cat "$GPU_DEV/governor" 2>/dev/null)
DMC_DEV=/sys/class/devfreq/dmc
dmc_saved=$(cat "$DMC_DEV/governor" 2>/dev/null)
restore() {
    [ -n "$cpu_saved" ] && echo "$cpu_saved" | sudo -n tee "$CPU_GOV" >/dev/null 2>&1
    [ -n "$gpu_saved" ] && echo "$gpu_saved" | sudo -n tee "$GPU_DEV/governor" >/dev/null 2>&1
    [ -n "$dmc_saved" ] && echo "$dmc_saved" | sudo -n tee "$DMC_DEV/governor" >/dev/null 2>&1
}
trap restore EXIT
echo performance | sudo -n tee "$CPU_GOV" >/dev/null 2>&1
[ -n "$GPU_DEV" ] && echo performance | sudo -n tee "$GPU_DEV/governor" >/dev/null 2>&1
[ -n "$dmc_saved" ] && echo performance | sudo -n tee "$DMC_DEV/governor" >/dev/null 2>&1

# FPS overlay: optional, scoped only to the game process, exact supported build.
fps_mode=on
[ ! -f "$GAMEDIR/fps-overlay.conf" ] || fps_mode=$(cat "$GAMEDIR/fps-overlay.conf" 2>/dev/null)
preload=""
if [ "$fps_mode" = on ] && [ "${NFSC_SKIP_FPS:-0}" != 1 ] && [ -r "$GAMEDIR/libnfsc_fps.so" ] && command -v sha256sum >/dev/null 2>&1; then
    fps_hash=$(sha256sum ./NFSC 2>/dev/null)
    if [ "${fps_hash%% *}" = 36d0d19107e0289f65bb3c8f45b7f463e5aa03d6fd3f4e7fc276d0773add8c8a ]; then
        echo "FPS overlay enabled"
        preload="./libnfsc_fps.so${LD_PRELOAD:+:$LD_PRELOAD}"
    else
        echo "FPS overlay skipped: unsupported executable"
    fi
else
    echo "FPS overlay disabled or unavailable"
fi

# Rotate only when the RG52 Mini's internal portrait panel is the sole output.
# Keep the preload local to NFSC, since the graphics menu uses the system SDL2.
if [ "${NFSC_SKIP_ROTATION:-0}" != 1 ] && [ -r libs/rg52rot.so ]; then
    portrait_panel=""
    for connector_status in /sys/class/drm/card*-*/status; do
        [ -r "$connector_status" ] || continue
        read -r connection < "$connector_status" || continue
        [ "$connection" = connected ] || continue
        case "$connector_status" in
            */card*-DSI-*/status)
                if grep -Fxq '720x1280' "${connector_status%/*}/modes" 2>/dev/null && [ -z "$portrait_panel" ]; then
                    portrait_panel="${connector_status%/*}"
                    continue
                fi
                ;;
        esac
        portrait_panel=""
        break
    done
    if [ -n "$portrait_panel" ]; then
        preload=${preload:-${LD_PRELOAD:-}}
        preload="./libs/rg52rot.so${preload:+:$preload}"
        export RG52ROT_DIR=${RG52ROT_DIR:-270}
        echo "rotation: $portrait_panel 720x1280, ${RG52ROT_DIR} degrees"
    fi
fi
if [ -n "$preload" ]; then LD_PRELOAD="$preload" ./NFSC & else ./NFSC & fi
game_pid=$!
# SELECT segurado + START 2x fecha o jogo (exitwatch.py), alem da saida do proprio jogo
if command -v python3 >/dev/null 2>&1 && [ -f libs/exitwatch.py ]; then
    python3 libs/exitwatch.py "$game_pid" &
    watch_pid=$!
fi
wait "$game_pid"
code=$?
[ -n "${watch_pid:-}" ] && kill "$watch_pid" 2>/dev/null
# fechado pelo exitwatch (SIGTERM, ou SIGKILL se travar): saida normal, sem mensagem de erro
case "$code" in 143|137) code=0 ;; esac
echo "exit $code $(date)"

if [ "$code" -ne 0 ]; then
    if grep -q "GLIBC_" "$GAMEDIR/launcher.log"; then
        show "  Firmware incompativel.\n\n  Este port precisa de um sistema mais novo\n  (testado no dArkOS, baseado no Debian 13)."
    elif grep -q "different release" logs/nfsc.log 2>/dev/null; then
        show "  Esta ISO e de outra versao do jogo.\n\n  Este port funciona somente com a versao USA\n  (NTSC) do Need for Speed: Carbon para Xbox."
    elif grep -q "Put the game in the assets folder" logs/nfsc.log 2>/dev/null; then
        show "  A ISO na pasta assets nao foi reconhecida.\n\n  Use a ISO do Need for Speed: Carbon (Xbox, versao USA)\n  no formato XISO, sem compactar."
    else
        show "  O jogo nao conseguiu iniciar (codigo $code).\n\n  Detalhes em $GAMEDIR/logs/nfsc.log\n  e $GAMEDIR/launcher.log"
    fi
fi
