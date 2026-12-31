#!/usr/bin/env python3
"""Ajusta o launcher que `pmu port new` gera. uso: launcher-patch.py "Ara Fell.sh"
1. versão na 1.a linha do log.txt; 2. telas em que o jogo cairia para 1x (720x720): desenha em 640x480 e a tela amplia."""
import sys
VERSION = 'ALPHA-1'
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
def rep(a, b):
    global s
    assert s.count(a) == 1, (a, s.count(a)); s = s.replace(a, b)
rep('echo "Ara Fell: $CFW_NAME on', 'echo "Ara Fell port ' + VERSION + ': $CFW_NAME on')
rep('# the 32-bit libraries first', '''# the game draws 240 lines at whole multiples and needs 320 columns for each: on a screen narrower than 4:3 (720x720)
# it would fall to a tiny picture. There it draws 640x480 and the port scales it to the screen's width, bars above and below.
if [ -z "${UA_ASPECT+x}" ] && [ -z "${UA_RENDER_SIZE+x}" ] && [ "${DISPLAY_WIDTH:-0}" -gt 0 ] && [ "${DISPLAY_HEIGHT:-0}" -gt 0 ]; then
  af_w=$DISPLAY_WIDTH; af_h=$DISPLAY_HEIGHT
  [ "$af_h" -gt "$af_w" ] && { af_w=$DISPLAY_HEIGHT; af_h=$DISPLAY_WIDTH; }   # portrait panel: the system turns the picture
  if [ $(( af_w * 3 )) -lt $(( af_h * 4 )) ]; then
    export UA_ASPECT=4:3 UA_RENDER_SIZE=640x480
    echo "screen narrower than 4:3: 640x480 scaled"
  elif [ "$af_w" -eq 640 ] && [ "$af_h" -eq 480 ]; then
    # the game would draw every pixel of its 320x240 picture four times: it draws once, the port doubles it (same picture)
    export UA_RENDER_SIZE=320x240 UA_RENDER_FILTER=nearest
    echo "640x480 screen: 320x240 doubled"
  fi
fi
# the 32-bit libraries first''')
rep('# the game draws 240 lines at whole', '''# lighter version of the game's sprite colour shader (same picture; the sky and the map layers cost most of the GPU time)
[ -d "$GAMEDIR/shaders" ] && export UA_SHADER_OVERRIDE="${UA_SHADER_OVERRIDE-$GAMEDIR/shaders}"
# the game draws 240 lines at whole''')
rep('cd "$GAMEDIR" || exit 1\nmv -f "$GAMEDIR/log.txt"', '''cd "$GAMEDIR" || exit 1
# Menu: start the game, update the port, send the log. Before the logs rotate. If it cannot open, the game starts as usual.
# To skip it: "export AF_NOMENU=1" in ports/arafell/port.env.
AF_SELF=$(readlink -f "$0")
if command -v python3 >/dev/null && [ -f "$GAMEDIR/menu/portmenu.py" ] && ! ( . ./port.env; [ -n "${AF_NOMENU:-}" ] ) 2>/dev/null; then
  SDL_GAMECONTROLLERCONFIG="${sdl_controllerconfig:-}" CFW_NAME="${CFW_NAME:-}" CFW_VERSION="${CFW_VERSION:-}" DEVICE_NAME="${DEVICE_NAME:-}" \\
    python3 "$GAMEDIR/menu/portmenu.py" "$GAMEDIR/menu/menu.json" "$AF_SELF" > "$GAMEDIR/menu.txt" 2>&1
  case $? in
    3) pm_finish; exit 0 ;;
    4) exec /bin/bash "$AF_SELF" ;;   # updated: run the new launcher
  esac
fi
mv -f "$GAMEDIR/log.txt"''')
# port.env is the user's (kept by updates); the port's own settings are in defaults.env
rep('[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"\n', '[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"\n[ -f "$GAMEDIR/defaults.env" ] && source "$GAMEDIR/defaults.env"\n')
open(p, 'w', encoding='utf-8', newline='\n').write(s); print('launcher ajustado')
