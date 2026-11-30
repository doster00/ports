#!/bin/bash
# Skelethrone: The Chronicles of Ericona: GameMaker (VM) pelo gmloader-next.
# O jogador copia os arquivos da versão Windows (GOG/Steam) para skelethrone/assets/.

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

GAMEDIR="/$directory/ports/skelethrone"
cd "$GAMEDIR"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

$ESUDO chmod +x "$GAMEDIR/gmloadernext.aarch64"

export LD_LIBRARY_PATH="/usr/lib:$GAMEDIR/lib:$GAMEDIR/libs:$LD_LIBRARY_PATH"
export controlfolder
export DEVICE_ARCH

# Primeira execução: monta assets/skelethrone.port (zip sem compressão) a partir de base.port + arquivos do jogo.
build_port() {
  local A="$GAMEDIR/assets"
  local STAGE="$A/stage"
  local DATA
  DATA=$(find "$A" -maxdepth 2 -name data.win -not -path "$STAGE/*" | head -n 1)
  [ -z "$DATA" ] && return 0
  local SRC
  SRC=$(dirname "$DATA")
  echo "[skelethrone] montando skelethrone.port a partir de $SRC"
  rm -rf "$STAGE" && mkdir -p "$STAGE/assets"
  # Tudo menos executável, DLLs e arquivos do GOG/Steam.
  for item in "$SRC"/*; do
    name=$(basename "$item")
    case "$name" in
      stage|base.port|skelethrone.port|install|__redist) continue ;;
      *.exe|*.dll|*.ico|*.lnk|goggame-*|goglog.ini|unins000.*|steam_appid.txt) rm -f "$item"; continue ;;
    esac
    mv "$item" "$STAGE/assets/"
  done
  mv "$STAGE/assets/data.win" "$STAGE/assets/game.droid"
  cp "$A/base.port" "$A/skelethrone.port.tmp"
  ( cd "$STAGE" && "$controlfolder/7zzs.${DEVICE_ARCH}" a -tzip -aoa -mx=0 "$A/skelethrone.port.tmp" assets/ ) || {
    echo "[skelethrone] falha ao montar o .port"; return 1; }
  mv "$A/skelethrone.port.tmp" "$A/skelethrone.port"
  # O plugin de vídeo do gmloader-next abre os .mp4 a partir de saves/.
  mkdir -p "$GAMEDIR/saves"
  mv "$STAGE/assets/"*.mp4 "$GAMEDIR/saves/" 2>/dev/null
  rm -rf "$STAGE"
  [ "$SRC" != "$A" ] && rmdir "$SRC" 2>/dev/null
  echo "[skelethrone] skelethrone.port pronto"
}

if [ ! -f "$GAMEDIR/assets/skelethrone.port" ] || find "$GAMEDIR/assets" -maxdepth 2 -name data.win | grep -q .; then
  pm_message "Preparando os arquivos do jogo na primeira execução. Isso leva alguns minutos."
  build_port || { pm_finish; exit 1; }
fi

if [ ! -f "$GAMEDIR/assets/skelethrone.port" ]; then
  pm_message "Copie os arquivos do jogo (Windows, com data.win) para ports/skelethrone/assets."
  sleep 5
  pm_finish
  exit 1
fi

echo "[skelethrone] CFW=$CFW_NAME DEVICE=$DEVICE_NAME RAM=${DEVICE_RAM}GB tela=${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"
free -m

$GPTOKEYB "gmloadernext.aarch64" -c "$GAMEDIR/skelethrone.gptk" &
pm_platform_helper "$GAMEDIR/gmloadernext.aarch64" >/dev/null
# Contador de fps opcional (libs/fpscount.so): linhas "[fps] N" no log.
PRELOAD=""
[ -f "$GAMEDIR/libs/fpscount.so" ] && PRELOAD="$GAMEDIR/libs/fpscount.so"
LD_PRELOAD="$PRELOAD" ./gmloadernext.aarch64 -c gmloader.json

pm_finish
