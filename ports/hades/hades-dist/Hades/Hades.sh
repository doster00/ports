#!/bin/bash
# Hades (community Android build, com.hades.port) on dArkOS - RG52 Mini, RG43H/RG43V (RK3562).
# Put Hades.sh and the hades/ folder in /roms/ports/, the APK in /roms/ports/hades/. Everything the game
# writes (saves, mods, logs) stays in /roms/ports/hades/
# (the game reads its assets straight from it, 3.6 GB).
#
# Consoles: R36S (RK3326, 1 GB), RG43V Pro (RK3562, 1 GB), RG43H Pro (RK3562, 1 or 2 GB), RG52 Mini (RK3562, 2 GB).
#   RK3326 or 1 GB of RAM: the game opens straight away, 4:3 with bigger text (Mods/FonteMaior), drawn at
#     80%; on an RK3562 landscape panel at 100% (that Vulkan path only takes a swapchain of the panel's size).
#     The first time, a menu builds the lighter textures from the player's APK (tools/texturas/convert.sh):
#     TexturasMetade on RK3326 (half size; the loader shows the frames itself, hd.cfg wsi=fake), TexturasLeves
#     on RK3562 with 1 GB (ASTC 8x8). Without them the game runs out of memory while loading. These consoles
#     run the game without EmulationStation (~120 MB more).
#   RK3562 with more RAM: on a portrait panel (RG52 Mini) a menu, Modo Qualidade (the panel's mode) or Modo
#     Performance (960x540); on a landscape panel the panel's own mode.
# Menus: dialog on tty1, the pad through gptokeyb; B / "Sair" goes back to EmulationStation.

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$PATH
case "${TERM:-}" in ''|unknown|dumb) export TERM=linux ;; esac   # o dialog precisa de um terminal conhecido
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd)/hades"
PORTS="$(dirname "$DIR")"
ME="Hades.sh"
CFG="$DIR/hd.cfg"
PCFG="$DIR/files/Library/Preferences/hades-port.cfg"
TEXMOD="$DIR/Mods/TexturasLeves"
cd "$DIR" || exit 1

# ---- the device ----------------------------------------------------------------------------------------
MODE_WH=""
for c in /sys/class/drm/card*-DSI-*/; do
  [ "$(cat "$c/status" 2>/dev/null)" = connected ] && { MODE_WH=$(head -1 "$c/modes" 2>/dev/null); break; }
done
PW=${MODE_WH%x*}; PH=${MODE_WH#*x}
LANDSCAPE=0; [ -n "$MODE_WH" ] && [ "$PW" -gt "$PH" ] 2>/dev/null && LANDSCAPE=1
if [ $LANDSCAPE = 1 ]; then NATIVE="${PW}x${PH}"; else NATIVE="${PH}x${PW}"; fi
[ -n "$MODE_WH" ] || NATIVE="1280x720"
RAM_MB=$(awk '/MemTotal/ {print int($2/1024)}' /proc/meminfo)
LOWMEM=0; [ "${RAM_MB:-2048}" -lt 1500 ] && LOWMEM=1
RK3326=0; grep -qa 'rk3326' /proc/device-tree/compatible 2>/dev/null && RK3326=1
TEXARG=""
if [ $RK3326 = 1 ]; then TEXMOD="$DIR/Mods/TexturasMetade"; TEXARG=--metade; LANDSCAPE=1; NATIVE="${PW}x${PH}"; fi
# Everything inside the port: the mods live in hades/Mods (the loader sends the importer there). Hades mods
# left in ports/Mods by an older version are moved in; ports/Mods goes away once empty.
if [ -d "$PORTS/Mods" ]; then
  mkdir -p "$DIR/Mods"
  for m in "$PORTS/Mods"/*/; do
    [ -f "$m/modfile.txt" ] || [ -f "$m/modfile.txt.off" ] || continue
    n=$(basename "$m"); [ -e "$DIR/Mods/$n" ] && rm -rf "$DIR/Mods/$n"; mv "$m" "$DIR/Mods/$n"
  done
  rmdir "$PORTS/Mods" 2>/dev/null
fi
# what an older version left in ports/ (libhades.so's importer files, its pipeline cache, reports)
rm -f "$PORTS"/mods-log.txt "$PORTS"/mods-status.txt "$PORTS"/mods-errors.txt "$PORTS"/mods-order.txt       "$PORTS"/pipelines.bin "$PORTS"/hades-build.log "$PORTS"/hades-make.log 2>/dev/null
# The port's mod importer loads every folder in Mods/. The mods made for one kind of console are switched off
# on the others (modfile.txt <-> modfile.txt.off), so a card moved between consoles still works:
#   TexturasMetade, FonteMaior: RK3326 only; TexturasLeves: RK3562 with 1 GB only.
mod_set() {   # $1 mod folder name, $2 1 = on / 0 = off
  local m="$DIR/Mods/$1"
  if [ "$2" = 1 ]; then [ -f "$m/modfile.txt.off" ] && mv -f "$m/modfile.txt.off" "$m/modfile.txt"
  else [ -f "$m/modfile.txt" ] && mv -f "$m/modfile.txt" "$m/modfile.txt.off"; fi
  return 0
}
LEVES=0; [ $RK3326 = 0 ] && [ $LOWMEM = 1 ] && LEVES=1
mod_set TexturasMetade $RK3326; mod_set FonteMaior 1; mod_set TexturasLeves $LEVES
mod_set TexturasMedias 0   # 5x5 -> 6x6 (convert.sh --6x6): does not fit in 1 GB, tested 15/11
HAS_TEX=0; [ -f "$TEXMOD/modfile.txt" ] && HAS_TEX=1

# ---- menu ----------------------------------------------------------------------------------------------
pad_off() { pgrep -f "gptokeyb.*$ME" | sudo xargs -r kill -9 2>/dev/null; }
pad_on() {
  pad_off
  [ -x /opt/inttools/gptokeyb ] || return
  sudo chmod 666 /dev/uinput
  SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt" \
    /opt/inttools/gptokeyb -1 "$ME" -c "$DIR/menu.gptk" > /dev/null 2>&1 &   # keys.gptk with B = Esc (cancel)
  disown
}
menu_end() {
  pad_off
  printf "\033c" > /dev/tty1
  sudo setfont /usr/share/consolefonts/Lat7-Terminus20x10.psf.gz 2>/dev/null
}
cfg_set() {   # $1 key, $2 value, $3 file (default hd.cfg)
  local f="${3:-$CFG}"
  if grep -qE "^$1=" "$f" 2>/dev/null; then sed -i -E "s|^$1=.*|$1=$2|" "$f"; else printf '%s=%s\n' "$1" "$2" >> "$f"; fi
}
current_mode() {
  local w; w=$(grep -E '^width=' "$CFG" | cut -d= -f2 | tr -d ' \r')
  if [ "$RK3326" = 1 ]; then [ "$w" = 0 ] && echo tela43 || echo tela169
  else [ "$w" = 960 ] && echo performance || echo qualidade; fi
}

make_textures() {
  printf "\033c" > /dev/tty1
  {
    echo "Gerando as texturas a partir do seu APK (25 a 40 minutos)."
    echo "Deixe o console ligado e na tomada."
    echo "B: cancela (o que ja ficou pronto e guardado; da proxima vez continua de onde parou)."
    echo
  } > /dev/tty1
  pad_on   # B = Esc on tty1
  sudo systemd-inhibit --what=sleep:idle --who=Hades --why="texturas" --mode=block \
    sudo -u "$(id -un)" bash "$DIR/tools/texturas/convert.sh" $TEXARG > /dev/tty1 2>&1 &
  local pid=$! rc k cancel=0
  while kill -0 $pid 2>/dev/null; do
    if read -r -s -n 1 -t 1 k < /dev/tty1 2>/dev/null && [ "$k" = $'\e' ]; then
      cancel=1
      sudo pkill -f "[t]ools/texturas/convert.sh" 2>/dev/null
      sudo pkill -x pkgreduce 2>/dev/null; sudo pkill -x astcenc 2>/dev/null
      break
    fi
  done
  wait $pid 2>/dev/null; rc=$?
  pad_off
  {
    echo
    if [ $cancel = 1 ]; then echo "Cancelado. O que ja ficou pronto esta guardado."
    elif [ $rc = 2 ]; then echo "Nada foi gerado: libere o espaco indicado acima e tente de novo."
    elif [ $rc != 0 ]; then echo "As texturas nao ficaram completas. Tente de novo: continua de onde parou."
    fi
    echo "Volta ao menu em 10 s."
  } > /dev/tty1 2>&1
  sleep 10
}

SELF="$(readlink -f "${BASH_SOURCE[0]}")"
if [ "${1:-}" = --jogo ]; then
  # segunda parte (console com pouca RAM): roda numa unidade propria do systemd, sem o EmulationStation,
  # que ocupa ~120 MB; a unidade o religa ao terminar (ExecStopPost)
  systemctl stop emulationstation 2>/dev/null
  CHOICE=$(current_mode)
else
# Two kinds of console (R36S, RG43V, RG43H 1 GB / RG52 Mini, RG43H 2 GB):
#   RK3326 or 1 GB of RAM: no choice to make, the game opens straight away (4:3, bigger text, drawn at 80%;
#     on an RK3562 landscape panel at 100%: the Vulkan path there only takes a swapchain of the panel's size)
#   RK3562 with more RAM: Qualidade / Performance on a portrait panel (RG52 Mini), the panel's own mode on a
#     landscape one
SIMPLES=0; { [ $RK3326 = 1 ] || [ $LOWMEM = 1 ]; } && SIMPLES=1
MENU=0; [ $SIMPLES = 0 ] && [ $LANDSCAPE = 0 ] && MENU=1
CHOICE=qualidade
if [ $MENU = 1 ] || { [ $SIMPLES = 1 ] && [ $HAS_TEX = 0 ]; }; then
sudo chmod 666 /dev/tty1
printf "\033c\e[?25l" > /dev/tty1
sudo setfont /usr/share/consolefonts/Uni2-TerminusBold22x11.psf.gz 2>/dev/null
while true; do
  pad_on
  ITEMS=()
  if [ $MENU = 1 ]; then
    ITEMS+=(qualidade "Modo Qualidade   ($NATIVE)" performance "Modo Performance (960x540)")
    TEXT="Escolha como o jogo vai rodar:\n\nQualidade: $NATIVE, imagem mais nitida, menos fps.\nPerformance: 960x540, imagem mais suave, mais fps.\n\nA escolha fica lembrada para a proxima vez."
  elif [ $HAS_TEX = 1 ]; then
    menu_end
    break
  elif [ $RK3326 = 1 ]; then
    ITEMS+=(texturas "Gerar texturas (1 vez, ~25 min)")
    TEXT="Antes de jogar, gere as texturas (1 vez, ~25 min, console na tomada). Elas sao feitas a partir do seu APK e ficam em ports/hades/Mods/TexturasMetade."
  else
    ITEMS+=(texturas "Gerar texturas leves (1 vez, ~40 min)")
    TEXT="Este console tem ${RAM_MB} MB de RAM: sem as texturas leves o jogo fecha por falta de memoria ao carregar. Gere uma vez (~40 min, console na tomada); elas sao feitas a partir do seu APK e ficam em ports/hades/Mods/TexturasLeves."
  fi
  CHOICE=$(dialog --backtitle "Hades" --title "Hades" --no-collapse --no-tags \
    --ok-label "Escolher" --cancel-label "Sair" --default-item "$(current_mode)" \
    --menu "$TEXT" 18 66 $(( ${#ITEMS[@]} / 2 )) "${ITEMS[@]}" 2>&1 > /dev/tty1)
  RC=$?
  menu_end
  [ $RC -ne 0 ] && exit 0      # Sair / B: back to EmulationStation
  if [ "$CHOICE" = texturas ]; then
    make_textures
    [ -f "$TEXMOD/modfile.txt" ] && HAS_TEX=1
    CHOICE=qualidade
    continue
  fi
  break
done
fi
case "$CHOICE" in
  performance) cfg_set width 960; cfg_set height 540 ;;
  *)           cfg_set width 0;   cfg_set height 0 ;;
esac
mkdir -p "$(dirname "$PCFG")"
[ -f "$PCFG" ] || printf 'fps=60\nlower=0\nres=80\n' > "$PCFG"
if [ $RK3326 = 1 ]; then
  # the loader shows the frames itself (Mali-G31: Vulkan with no window system), the textures at half size,
  # the FMOD sample data in a file on the card, the two busy threads on cores of their own. 4:3 at 100%
  # (640x480, the panel's own): at 80% (4:3 or 16:9) the text could not be read; 100% costs fps (~20 in
  # the House against 26-27 at 80%). res=70 crops the picture.
  cfg_set wsi fake; cfg_set texhalf 1; cfg_set vkblock 32; cfg_set filemap eb58c; cfg_set pin 1
  cfg_set width 0; cfg_set height 0
  cfg_set res 100 "$PCFG"
else
  # RK3562: the game's two busy threads on cores of their own; with 1 GB also the FMOD sample data in a
  # file on the card and smaller video-memory blocks (RG43H: 14-22 -> 21-24 fps, steadier)
  cfg_set wsi sdl; cfg_set texhalf 0; cfg_set pin 1
  if [ $LOWMEM = 1 ]; then cfg_set vkblock 32; cfg_set filemap eb58c; else cfg_set vkblock 0; cfg_set filemap ""; fi
  if [ $LANDSCAPE = 1 ] && [ $SIMPLES = 1 ]; then
    # 1 GB, landscape panel (RG43V/RG43H): drawn at 80% and scaled by the loader (the R36S path, wsi=fake):
    # 25-29 fps in the House against 21-24 at the panel's 1024x768 through the Vulkan path
    # 16:9 with black bars (the game believes the screen is <panel width> x 9/16 of it)
    cfg_set wsi fake; cfg_set res 80 "$PCFG"; cfg_set width "$PW"; cfg_set height $(( PW * 9 / 16 ))
  elif [ $LANDSCAPE = 1 ]; then cfg_set res 100 "$PCFG"    # landscape panel: the swapchain must be the panel's size
  elif [ $SIMPLES = 1 ]; then cfg_set res 80 "$PCFG"; fi   # 1 GB, portrait panel (the dArkOS layer scales)
fi
# bigger text for small screens (Mods/FonteMaior, made from the player's APK in a few seconds), all consoles
[ -f "$DIR/Mods/FonteMaior/modfile.txt" ] || bash "$DIR/tools/texturas/fonte.sh" >/dev/null 2>&1
# pouca RAM: o jogo roda sem o EmulationStation. Este script e filho do ES (parar o ES o mataria), entao
# a segunda parte vai para uma unidade propria do systemd, que religa o ES no fim.
if [ $LOWMEM = 1 ] && command -v systemd-run >/dev/null; then
  sudo systemctl reset-failed hades-jogo 2>/dev/null
  sudo systemd-run --collect --no-block --unit=hades-jogo \
    --property=ExecStopPost=/bin/systemctl\ start\ emulationstation /bin/bash "$SELF" --jogo && exit 0
fi
fi

# ---- the game ------------------------------------------------------------------------------------------
exec > "$DIR/log.txt" 2>&1
echo "== $(date) - mode: $CHOICE, panel $MODE_WH (landscape=$LANDSCAPE, rk3326=$RK3326), RAM ${RAM_MB} MB, texturas=$HAS_TEX"

# First run: unpack libhades.so from the APK
if [ ! -f lib/libhades.so ]; then
  printf "\033c" > /dev/tty1 2>/dev/null
  echo "Hades: preparing (first run only)..." > /dev/tty1 2>/dev/null
  bash ./setup.sh || { echo "setup failed"; exit 1; }
fi

[ -x ./hdloader ] || { echo "hdloader missing: build it (tools/build-on-device.sh)"; exit 1; }

export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0
# the loader draws through the host Vulkan (Mali); on the RG52 Mini the dArkOS layer turns the portrait
# panel landscape
export VK_INSTANCE_LAYERS="${VK_INSTANCE_LAYERS:-}"
# R36S: straight to the Mali ICD (the loader's device-select layer and others only cost memory)
[ $RK3326 = 1 ] && [ -f /usr/share/vulkan/icd.d/mali_icd.json ] && export VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/mali_icd.json

sudo perfmax performance 2>/dev/null
# R36S: the game is held back by the CPU; while it runs the cores may use the top step the kernel offers
# (1368 MHz, above the 1296 MHz dArkOS caps them at), put back on exit
CPUF=/sys/devices/system/cpu/cpu0/cpufreq
OLDMAX=""
if [ $RK3326 = 1 ] && grep -qw 1368000 $CPUF/scaling_available_frequencies 2>/dev/null; then
  OLDMAX=$(cat $CPUF/scaling_max_freq)
  echo 1368000 | sudo tee $CPUF/scaling_max_freq >/dev/null
  echo "cpu: max $(cat $CPUF/scaling_max_freq) (was $OLDMAX)"
fi
./hdloader -c hd.cfg
rc=$?
[ -n "$OLDMAX" ] && echo $OLDMAX | sudo tee $CPUF/scaling_max_freq >/dev/null
sudo perfnorm 2>/dev/null
echo "== hdloader exit $rc"
printf "\033c" > /dev/tty1
