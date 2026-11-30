#!/bin/bash
#
# Opcoes -> Ferramentas -> Force Close
#
# Fechar a forca jogos e ports travados: com o Force Close ativado, segurar START + L3 fecha tudo o que
# foi aberto depois de ligar o console e volta ao EmulationStation. A ferramenta so ativa (liga o servico
# forceclose.service e o poe no boot) ou desativa (para e tira do boot: o console fica como era).
# Opcoes avancadas em forceclose/forceclose.conf, ao lado deste script (editavel tambem pelo PC).
#
# Menu em dialog na tela de texto, no padrao das ferramentas do dArkOS (Wifi, Bluetooth, DDR Overclock).

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$PATH
DIR="$(cd "$(dirname "$0")" && pwd)/forceclose"
CONF="$DIR/forceclose.conf"
UNIT=/etc/systemd/system/forceclose.service
ME="Force Close.sh"
W=70
BACK="Force Close - saida de emergencia (START+L3)"

info() { dialog --backtitle "$BACK" --title "Force Close" --infobox "$1" 7 $W > /dev/tty1; }
msg() { dialog --backtitle "$BACK" --title "Force Close" --no-collapse --msgbox "$1" "${2:-12}" $W > /dev/tty1; }
ask() { dialog --backtitle "$BACK" --title "Force Close" --no-collapse --yes-label "${3:-Sim}" --no-label "${4:-Cancelar}" --yesno "$1" "${2:-12}" $W > /dev/tty1; }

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

# --- opcoes (forceclose.conf) ---------------------------------------------------------------------------------
conf_get() {   # $1 chave, $2 padrao
  local v
  v=$(grep -E "^[[:space:]]*$1[[:space:]]*=" "$CONF" 2>/dev/null | tail -n 1 | cut -d= -f2 | tr -d ' \r')
  echo "${v:-$2}"
}

# --- servico -----------------------------------------------------------------------------------------------
installed() { [ -f "$UNIT" ]; }
active() { [ "$(systemctl is-active forceclose.service 2>/dev/null)" = active ]; }

# copia o servico para o sistema (tambem atualiza uma versao anterior) e liga
activate() {
  if ! command -v python3 > /dev/null; then
    msg "O Force Close precisa do python3, que este sistema nao tem.\n\nNada foi mudado." 9
    return 1
  fi
  [ -f "$CONF" ] || cp "$DIR/forceclose.conf.padrao" "$CONF"
  info "\nAtivando o Force Close..."
  # versao de teste anterior, com o nome "resgate": sai do sistema
  if [ -f /etc/systemd/system/resgate.service ]; then
    sudo systemctl disable --now resgate.service > /dev/null 2>&1
    sudo rm -rf /etc/systemd/system/resgate.service /opt/resgate /run/resgate
  fi
  sudo mkdir -p /opt/forceclose &&
  sudo cp "$DIR/forceclose.py" /opt/forceclose/forceclose.py &&
  sed "s|@CONF@|$CONF|" "$DIR/forceclose.service" | sudo tee "$UNIT" > /dev/null &&
  sudo systemctl daemon-reload &&
  sudo systemctl enable forceclose.service > /dev/null 2>&1 &&
  sudo systemctl restart forceclose.service
  sleep 1
  if active; then
    msg "Force Close ATIVADO.\n\nAperte START + L3 (afunde o analogico esquerdo) juntos para fechar o que estiver aberto e voltar ao EmulationStation.\n\nEle tambem sobe sozinho quando o console liga." 11
  else
    msg "O servico do Force Close nao subiu.\n\nPara ver o motivo, por SSH: journalctl -u forceclose" 9
  fi
}

deactivate() {
  sudo systemctl disable --now forceclose.service > /dev/null 2>&1
  msg "Force Close DESATIVADO.\n\nO console volta a ser como era antes: START + L3 funciona so como cada jogo define, e o servico nao sobe no proximo boot.\n\nPara religar, abra esta ferramenta de novo." 11
}

# um servico ativo com uma versao anterior do forceclose.py: atualiza
refresh_if_old() {
  if active && ! cmp -s "$DIR/forceclose.py" /opt/forceclose/forceclose.py; then
    sudo cp "$DIR/forceclose.py" /opt/forceclose/forceclose.py
    sed "s|@CONF@|$CONF|" "$DIR/forceclose.service" | sudo tee "$UNIT" > /dev/null
    sudo systemctl daemon-reload
    sudo systemctl restart forceclose.service
  fi
}

main_menu() {
  refresh_if_old
  if active; then
    dialog --backtitle "$BACK" --title "Force Close" --no-collapse --yes-label "Desativar" --no-label "Sair" \
      --yesno "Force Close esta ATIVADO.\n\nAperte START + L3 (afunde o analogico esquerdo) juntos para fechar o jogo ou port que estiver aberto e voltar ao EmulationStation. Sem nada aberto, nao faz nada.\n\nCuidado: e como tirar da tomada, o que nao foi salvo se perde.\n\nDesativar volta o console a ser como era antes." 16 $W > /dev/tty1 && deactivate
  else
    dialog --backtitle "$BACK" --title "Force Close" --no-collapse --yes-label "Ativar" --no-label "Sair" \
      --yesno "Force Close esta DESATIVADO.\n\nAtivado, apertar START + L3 (afundar o analogico esquerdo) juntos fecha o jogo ou port que estiver aberto e volta ao EmulationStation, mesmo travado ou sem saida pelo SELECT + START.\n\nCuidado: e como tirar da tomada, o que nao foi salvo se perde." 15 $W > /dev/tty1 && activate
  fi
  ExitMenu
}

sudo chmod 666 /dev/tty1
printf "\033c" > /dev/tty1
printf "\e[?25l" > /dev/tty1
sudo setfont /usr/share/consolefonts/Uni2-TerminusBold22x11.psf.gz 2>/dev/null
dialog --clear
trap ExitMenu EXIT
trap 'exit 0' TERM INT HUP
if ! command -v dialog > /dev/null; then
  printf "\n\n  O Force Close precisa do dialog, que este sistema nao tem.\n" > /dev/tty1
  sleep 5
  exit 1
fi
pad_on
main_menu
