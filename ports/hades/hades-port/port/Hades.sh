#!/bin/bash
# Hades (community Android build, com.hades.port) on dArkOS - RG52 Mini.
# Put Hades.sh and the hades/ folder in /roms/ports/, the APK in /roms/ports/hades/ (the game reads
# its assets straight from it, 3.6 GB). Study build, not distributed.
#
# Before the game: a menu (dialog on tty1, the pad through gptokeyb, as the dArkOS tools do) to pick
#   Modo Qualidade    - 1280x720 (hd.cfg width=0 height=0: the panel's own mode)
#   Modo Performance  - 960x540  (hd.cfg width=960 height=540)
# The choice is written to hd.cfg and is the default next time. B / "Sair" goes back to EmulationStation.

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$PATH
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd)/hades"
ME="Hades.sh"
CFG="$DIR/hd.cfg"
cd "$DIR" || exit 1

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
cfg_set() {   # $1 key, $2 value
  if grep -qE "^$1=" "$CFG"; then sed -i -E "s|^$1=.*|$1=$2|" "$CFG"; else printf '%s=%s\n' "$1" "$2" >> "$CFG"; fi
}
current_mode() { [ "$(grep -E '^width=' "$CFG" | cut -d= -f2 | tr -d ' \r')" = 960 ] && echo performance || echo qualidade; }

sudo chmod 666 /dev/tty1
printf "\033c\e[?25l" > /dev/tty1
sudo setfont /usr/share/consolefonts/Uni2-TerminusBold22x11.psf.gz 2>/dev/null
pad_on
CHOICE=$(dialog --backtitle "Hades - RG52 Mini" --title "Modo de video" --no-collapse \
  --ok-label "Jogar" --cancel-label "Sair" --default-item "$(current_mode)" \
  --menu "Escolha como o jogo vai rodar:\n\nQualidade: 1280x720, imagem mais nitida, menos fps.\nPerformance: 960x540, imagem mais suave, mais fps.\n\nA escolha fica lembrada para a proxima vez." 16 62 2 \
    qualidade   "Modo Qualidade   (1280x720)" \
    performance "Modo Performance (960x540)" \
  2>&1 > /dev/tty1)
RC=$?
menu_end
[ $RC -ne 0 ] && exit 0      # Sair / B: back to EmulationStation
case "$CHOICE" in
  performance) cfg_set width 960; cfg_set height 540 ;;
  *)           cfg_set width 0;   cfg_set height 0 ;;
esac

# ---- the game ------------------------------------------------------------------------------------------
exec > "$DIR/log.txt" 2>&1
echo "== $(date) - mode: $CHOICE"

# First run: unpack libhades.so from the APK
if [ ! -f lib/libhades.so ]; then
  printf "\033c" > /dev/tty1 2>/dev/null
  echo "Hades: preparing (first run only)..." > /dev/tty1 2>/dev/null
  bash ./setup.sh || { echo "setup failed"; exit 1; }
fi

[ -x ./hdloader ] || { echo "hdloader missing: build it (tools/build-on-device.sh)"; exit 1; }

export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0
# the loader draws through the host Vulkan (Mali); the dArkOS layer turns the portrait panel landscape
export VK_INSTANCE_LAYERS="${VK_INSTANCE_LAYERS:-}"

sudo perfmax performance 2>/dev/null
./hdloader -c hd.cfg
rc=$?
sudo perfnorm 2>/dev/null
echo "== hdloader exit $rc"
printf "\033c" > /dev/tty1
