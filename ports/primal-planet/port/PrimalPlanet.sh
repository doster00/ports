#!/bin/bash
# PORTMASTER: primalplanet.zip, PrimalPlanet.sh
# Primal Planet (Godot 4.4.1) — o project.pck da versão de Switch roda no runtime Godot 4.4.1 Linux ARM64 do PortMaster
# (godot_4.4.1.squashfs) com GLES3 (opengl3_es) sobre Westonpack (Xwayland + crusty_x11egl). Port: doster00.
# Dados do jogo NÃO vêm com o port: ponha o project.pck da sua cópia em ports/primalplanet/gamedata/.

# ---- O EmulationStation fecha durante o jogo (o jogo chega a ~1,45 GB de RAM) e volta ao sair.
# Para mantê-lo aberto, crie um arquivo vazio chamado keepes em ports/primalplanet/.
PP_SELF=$(readlink -f "$0")
if [ -z "${PP_DETACHED:-}" ] && [ ! -f "$(dirname "$PP_SELF")/primalplanet/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="primalplanet-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E PP_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" \
    /bin/bash "$PP_SELF"
fi
if [ "${PP_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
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

GAMEDIR="/$directory/ports/primalplanet"
cd "$GAMEDIR" || exit 1
mv -f "$GAMEDIR/log.txt" "$GAMEDIR/log.prev.txt" 2>/dev/null
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "Primal Planet: $CFW_NAME on $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

if [ ! -f "$GAMEDIR/gamedata/project.pck" ]; then
  pm_message "Primal Planet: put project.pck from your copy of the game in ports/primalplanet/gamedata/ and launch again."
  sleep 8; pm_finish; exit 1
fi

# Texturas só-S3TC do pck da Switch não carregam sem S3TC na GPU (a 1.ª fase fica carregando para sempre):
# pckfix.py troca "path.s3tc=" por "path=" no próprio pck, sem mudar tamanho (backup em project.pck.pckfix.json; --revert desfaz).
if ! python3 "$GAMEDIR/pckfix.py" "$GAMEDIR/gamedata/project.pck" --check >/dev/null 2>&1; then
  pm_message "Primal Planet: adjusting project.pck for this GPU (once)..."
  python3 "$GAMEDIR/pckfix.py" "$GAMEDIR/gamedata/project.pck" || { pm_message "pckfix failed, see log.txt"; sleep 8; pm_finish; exit 1; }
fi
# Desenha na resolução base (320x180) e amplia: ~18 -> ~28 FPS no RG43H, mesma imagem (escala inteira). Apague o arquivo para voltar ao original.
[ -f "$GAMEDIR/gamedata/override.cfg" ] || printf '[display]\n\nwindow/stretch/mode="viewport"\n' > "$GAMEDIR/gamedata/override.cfg"

# runtimes do PortMaster (baixa se faltar, como os ports Godot oficiais)
for rt in godot_4.4.1 weston_pkg_0.2; do
  if [ ! -f "$controlfolder/libs/${rt}.squashfs" ]; then
    if [ ! -f "$controlfolder/harbourmaster" ]; then
      pm_message "This port needs the PortMaster runtime ${rt}. Update PortMaster."; sleep 5; pm_finish; exit 1
    fi
    $ESUDO $controlfolder/harbourmaster --quiet --no-check runtime_check "${rt}.squashfs"
  fi
done
godot_dir="$HOME/godot"; weston_dir=/tmp/weston
$ESUDO mkdir -p "$godot_dir" "$weston_dir"
$ESUDO umount "$godot_dir" 2>/dev/null; $ESUDO umount "$weston_dir" 2>/dev/null
$ESUDO mount "$controlfolder/libs/godot_4.4.1.squashfs" "$godot_dir"
$ESUDO mount "$controlfolder/libs/weston_pkg_0.2.squashfs" "$weston_dir"

# saves e configuração do jogo ficam na pasta do port
CONFDIR="$GAMEDIR/conf"; mkdir -p "$CONFDIR"

# Select + Start fecha o jogo (exitwatch.py lê o pad direto; o Godot roda como root sob o Westonpack)
$ESUDO python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" godot441.aarch6 &
watch_pid=$!

# Opções: PP_ARGS (ex.: "--print-fps") e PP_PERF (ex.: perfmax) em ports/primalplanet/port.env
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"
[ -n "${PP_PERF:-}" ] && command -v "$PP_PERF" >/dev/null && $ESUDO "$PP_PERF" >/dev/null 2>&1

$ESUDO env GODOT_SILENCE_ROOT_WARNING=1 SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" XDG_DATA_HOME="$CONFDIR" \
  $weston_dir/westonwrap.sh headless noop kiosk crusty_x11egl \
  "$godot_dir/godot441.aarch64" --main-pack "$GAMEDIR/gamedata/project.pck" \
  --display-driver x11 --rendering-driver opengl3_es --audio-driver ALSA \
  --resolution ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT} -f ${PP_ARGS:-}
echo "game exited ($?)"

$ESUDO kill $watch_pid 2>/dev/null
$ESUDO $weston_dir/westonwrap.sh cleanup
$ESUDO umount "$godot_dir" 2>/dev/null; $ESUDO umount "$weston_dir" 2>/dev/null
[ -n "${PP_PERF:-}" ] && command -v perfnorm >/dev/null && $ESUDO perfnorm >/dev/null 2>&1
pm_finish
