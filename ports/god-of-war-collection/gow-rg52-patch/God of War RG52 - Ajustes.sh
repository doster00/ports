#!/bin/bash
# God of War Collection (patch RG52): menu de ajustes de imagem.
# Grava em gow-collection-vita/rg52.env; vale na proxima vez que o jogo abrir pelo "God of War RG52".
# Menu em dialog na tela de texto, no padrao das ferramentas do dArkOS.

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$PATH
GAMEDIR="$(cd "$(dirname "$0")" && pwd)/gow-collection-vita"
ENV="$GAMEDIR/rg52.env"
ME="God of War RG52 - Ajustes.sh"
W=70
BACK="God of War Collection - ajustes de imagem (RG52)"

msg() { dialog --backtitle "$BACK" --title "Ajustes" --no-collapse --msgbox "$1" "${2:-10}" $W > /dev/tty1; }

pad_off() { pgrep -f "gptokeyb.*$ME" | sudo xargs -r kill -9 2>/dev/null; }
pad_on() {
  pad_off
  [ -x /opt/inttools/gptokeyb ] || return
  sudo chmod 666 /dev/uinput
  export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
  /opt/inttools/gptokeyb -1 "$ME" -c "/opt/inttools/keys.gptk" > /dev/null 2>&1 &
  disown
}
ExitMenu() {
  trap - EXIT
  printf "\033c" > /dev/tty1
  pad_off
  sudo setfont /usr/share/consolefonts/Lat7-Terminus20x10.psf.gz 2>/dev/null
  exit 0
}

# --- rg52.env -------------------------------------------------------------------------------------------
get() {   # $1 chave, $2 padrao
  local v
  v=$(grep -E "^[[:space:]]*$1=" "$ENV" 2>/dev/null | tail -n 1 | cut -d= -f2 | tr -d ' \r')
  echo "${v:-$2}"
}
put() {   # $1 chave, $2 valor
  if grep -qE "^[[:space:]]*$1=" "$ENV"; then
    sed -i -E "s|^[[:space:]]*$1=.*|$1=$2|" "$ENV"
  else
    printf '%s=%s\n' "$1" "$2" >> "$ENV"
  fi
}
del() { sed -i -E "/^[[:space:]]*$1=/d" "$ENV"; }   # sem a linha, vale o padrao do port
set_res() { put GOW_VITA_INTERNAL_RESOLUTION "$1"; put GOW_VITA_INTERNAL_RESOLUTION_GOW2 "$1"; }

# os dois modos; "padroes" = como o port veio (sem a linha GOW_VITA_PACING vale o ritmo do port)
modo() {
  local r m s p
  r=$(get GOW_VITA_INTERNAL_RESOLUTION 640x360); m=$(get GOWFX_MSAA 0); s=$(get GOWFX_SHARPEN 0); p=$(get GOW_VITA_PACING padrao)
  if [ "$r" = 720x408 ] && [ "$m" = 2 ] && [ "$s" != 0 ] && [ "$p" = 2 ]; then echo "Graficos melhorados"
  elif [ "$r" = 640x360 ] && [ "$m" = 0 ] && { [ "$s" = 0 ] || [ "$s" = 0.0 ]; } && [ "$p" = padrao ]; then echo "Graficos padroes"
  else echo "personalizado (rg52.env editado a mao)"; fi
}

main_menu() {
  local c
  c=$(dialog --backtitle "$BACK" --title "Ajustes" --no-collapse --ok-label "Escolher" --cancel-label "Sair" \
    --default-item "$( [ "$(modo)" = "Graficos padroes" ] && echo padroes || echo melhorados )" \
    --menu "Agora: $(modo)\n\nGraficos padroes: tudo como o port veio, so abrindo no RG52 (3D em 640x360; no GoW1, 20 fps de imagem).\n\nGraficos melhorados: 3D em 720x408 (resolucao original do Vita), antialiasing 2x, nitidez e 30 fps.\n\nVale na proxima vez que o jogo abrir pelo \"God of War RG52\"." 20 $W 2 \
      padroes "Graficos padroes" \
      melhorados "Graficos melhorados" \
    2>&1 > /dev/tty1) || ExitMenu
  case "$c" in
    padroes) set_res 640x360; put GOWFX_MSAA 0; put GOWFX_SHARPEN 0; del GOW_VITA_PACING
             msg "Graficos padroes escolhidos.\n\nO jogo abre como o port veio, so com o necessario para rodar no RG52." 9 ;;
    melhorados) set_res 720x408; put GOWFX_MSAA 2; put GOWFX_SHARPEN 1.0; put GOW_VITA_PACING 2
             msg "Graficos melhorados escolhidos.\n\n3D em 720x408, antialiasing 2x, nitidez e 30 fps." 9 ;;
  esac
  ExitMenu
}

if [ ! -f "$ENV" ]; then
  if [ -f "$GAMEDIR/rg52/rg52.env.default" ]; then cp "$GAMEDIR/rg52/rg52.env.default" "$ENV"
  else
    sudo chmod 666 /dev/tty1
    printf "\033c\n\n  Patch RG52 do God of War nao encontrado em\n  %s\n" "$GAMEDIR" > /dev/tty1; sleep 5; exit 1
  fi
fi
sudo chmod 666 /dev/tty1
printf "\033c" > /dev/tty1
printf "\e[?25l" > /dev/tty1
sudo setfont /usr/share/consolefonts/Uni2-TerminusBold22x11.psf.gz 2>/dev/null
dialog --clear
trap ExitMenu EXIT
trap 'exit 0' TERM INT HUP
pad_on
main_menu
