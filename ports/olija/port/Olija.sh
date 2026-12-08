#!/bin/bash
# PORTMASTER: olija.zip, Olija.sh

# ---- O EmulationStation fecha durante o jogo (no R36S libera ~100-230 MB) e volta ao sair.
# Para mantê-lo aberto, crie um arquivo vazio chamado keepes em ports/olija/.
# Um launcher do ES está no cgroup do ES: `systemctl stop emulationstation` o mataria junto. Por isso ele se relança
# como serviço próprio (systemd-run) e esse serviço para o ES; ExecStopPost religa o ES quando o serviço acaba,
# mesmo se o jogo cair (o "+" roda o comando como root).
OLIJA_SELF=$(readlink -f "$0")
if [ -z "${OLIJA_DETACHED:-}" ] && [ ! -f "$(dirname "$OLIJA_SELF")/olija/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="olija-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E OLIJA_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" \
    /bin/bash "$OLIJA_SELF"
fi
if [ "${OLIJA_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo -n systemctl stop emulationstation && echo "EmulationStation parado (volta ao sair)" > /tmp/olija-es.txt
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

# Olija on Unity's own Android player, run natively on the handheld's 32-bit userland by
# portmaster-unity's ua_host. On the first launch the setup builds the game from your copy in
# ports/olija/gamedata/ (see README.md there). Made with `pmu port new` (android route).

GAMEDIR="/$directory/ports/olija"
cd "$GAMEDIR" || exit 1
mv -f "$GAMEDIR/log.txt" "$GAMEDIR/log.prev.txt" 2>/dev/null
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "Olija: $CFW_NAME on $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}, RAM $(awk '/MemTotal/{print int($2/1024)" MB"}' /proc/meminfo)"

# ua_host is a 32-bit (armhf) program: the system needs a 32-bit userland (e.g. Knulli's /lib32)
if [ ! -e /lib/ld-linux-armhf.so.3 ]; then
  pm_message "Olija needs a 32-bit (armhf) userland, which this system does not have (no /lib/ld-linux-armhf.so.3)."
  sleep 8
  pm_finish
  exit 1
fi

# Rockchip handhelds on vendor kernels (dArkOS, ArkOS): the video decoder's nodes are root-only while
# ports run as a user, and the port's libpmhwdec (pmhwdec/) needs them for the videos. They are opened to
# the video group for the game and put back exactly as they were when it ends (Knifethrower's fix;
# PortMaster's Moonlight opens the same nodes). Nothing changes where they are usable already.
pmhwdec_nodes=()
if [ -d "$GAMEDIR/pmhwdec" ]; then
  for n in /dev/vpu_service /dev/hevc_service; do
    { [ -e "$n" ] && ! { [ -r "$n" ] && [ -w "$n" ]; }; } || continue
    o=$(stat -c '%u:%g:%a' "$n") || continue
    $ESUDO chgrp video "$n" && $ESUDO chmod 660 "$n" && pmhwdec_nodes+=("$n:$o") && echo "$n: opened to the video group (was $o)"
  done
fi
pmhwdec_restore() {
  local e n o
  for e in "${pmhwdec_nodes[@]}"; do
    n=${e%%:*}; o=${e#*:}
    $ESUDO chown "${o%:*}" "$n"; $ESUDO chmod "${o##*:}" "$n"; echo "$n: put back ($o)"
  done
  pmhwdec_nodes=()
}
trap 'pmhwdec_restore; pm_message_end' EXIT   # funcs.txt set pm_message_end as the EXIT trap: a second trap replaces it

# ---- first launch: build the game from your copy (PortMaster's patcher shows the progress)
if [ ! -f "$GAMEDIR/.setup_done" ]; then
  if [ -f "$GAMEDIR/setup/patchscript" ] && [ -f "$controlfolder/utils/patcher.txt" ]; then
    export GAMEDIR DEVICE_ARCH controlfolder
    chmod +x "$GAMEDIR/setup/patchscript"
    export PATCHER_FILE="$GAMEDIR/setup/patchscript"
    export PATCHER_GAME="Olija"
    export PATCHER_TIME="a few minutes, once"
    [ -f "$GAMEDIR/setup/questions.lua" ] && export PATCHER_QUESTIONS="$GAMEDIR/setup/questions.lua"
    source "$controlfolder/utils/patcher.txt"
    cd "$GAMEDIR"   # the patcher runs in this shell and may leave another working directory
  fi
  if [ ! -f "$GAMEDIR/.setup_done" ]; then
    if [ -f "$GAMEDIR/setup/patchscript" ]; then
      pm_message "Olija is not set up yet: put the Windows build of Olija (Unity 2020.3.21f1): its folder, the archive it came in (.zip, .7z, .tar.gz) in ports/olija/gamedata and launch again (ports/olija/README.md; log: ports/olija/patchlog.txt)."
    else    # (no setup to run: the port's folder without its setup/, e.g. deleted, or copied without it)
      pm_message "Olija is not set up and its setup files are missing. Install the port again (unzip it over your ports folder), put the Windows build of Olija (Unity 2020.3.21f1): its folder, the archive it came in (.zip, .7z, .tar.gz) in ports/olija/gamedata if it is not there any more, and launch again."
    fi
    sleep 8
    pm_finish
    exit 1
  fi
fi

# ---- a game set up by an earlier release: what this release's setup does that it has not had yet
# (setup/update, once: the setup folder comes with each release and goes when it is done)
if [ -f "$GAMEDIR/setup/update" ] && [ -f "$controlfolder/utils/patcher.txt" ]; then
  export GAMEDIR DEVICE_ARCH controlfolder
  chmod +x "$GAMEDIR/setup/update"
  export PATCHER_FILE="$GAMEDIR/setup/update"
  export PATCHER_GAME="Olija"
  export PATCHER_TIME="a few minutes, once"
  unset PATCHER_QUESTIONS
  source "$controlfolder/utils/patcher.txt"
  cd "$GAMEDIR"   # the patcher runs in this shell and may leave another working directory
fi

# ---- the game is set up: what a setup cut off right after it marked the game set up left behind,
# and the setup files a release unzipped over the set-up game brings again, are not needed to play
# (setup/update still there: the update has not run or not finished, and runs at the next launch)
if [ ! -f "$GAMEDIR/setup/update" ]; then
  for d in setup donor gamedata/.setup; do
    [ -d "$GAMEDIR/$d" ] && rm -rf "${GAMEDIR:?}/$d" && echo "removed $d: the setup's, not needed to play"
  done
fi

# the built-in pad reaches the game as an Android gamepad (ua_host: SDL GameController ->
# KeyEvent and MotionEvent)
export SDL_GAMECONTROLLERCONFIG="${SDL_GAMECONTROLLERCONFIG:-$sdl_controllerconfig}"
# audio: the system's default ALSA device, else (a sound server holding the card and no 32-bit
# client libraries) raw PCM piped into pw-cat / pacat
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-alsa}
export UA_FPS=${UA_FPS:-10}                     # a line of frame statistics every 10 s in log.txt
# the game's options (port.env), and the setup's answers that apply when the game runs
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"
[ -f "$GAMEDIR/answers.env" ] && source "$GAMEDIR/answers.env"
# ua_host's layers that leave the picture and the play as they are (docs/runtime.md; port.env or the
# environment wins, an empty value turns one off): the methods a run compiled, compiled at the next launch
# over the title and the first load; dynamic geometry in ranges of one buffer; Unity's GLES buffer pool in
# O(1) lists (its own player versions); the main thread waiting for the last present at its frame's end
[ -n "${UA_JIT_WARM+x}" ] || export UA_JIT_WARM=1
[ -n "${UA_GL_ARENA+x}" ] || export UA_GL_ARENA=1
[ -n "${UA_GLES_POOL+x}" ] || export UA_GLES_POOL=1
[ -n "${UA_PRESENT_SYNC+x}" ] || export UA_PRESENT_SYNC=end
# handhelds without analog sticks whose pad mapping still names a left stick: where PortMaster says there are
# none (device_info.txt: ANALOG_STICKS=0), auto means a pad without sticks
if [ "${ANALOG_STICKS:-2}" = 0 ]; then
  case "${UA_DPAD_STICK:-}" in auto|auto,both) export UA_DPAD_STICK=${UA_DPAD_STICK/auto/1} ;; esac
fi
# a Wwise game: ua_host's own Wwise player plays the banks the setup converted (set UA_WWISE_DATA= empty for none)
[ -d "$GAMEDIR/wwise" ] && export UA_WWISE_DATA="${UA_WWISE_DATA-$GAMEDIR/wwise}"
# an FMOD Studio game: ua_host's own FMOD player plays the banks the setup converted (set UA_FMOD_DATA= empty for none)
[ -d "$GAMEDIR/fmod" ] && export UA_FMOD_DATA="${UA_FMOD_DATA-$GAMEDIR/fmod}"
chmod +x "$GAMEDIR/ua_host"
[ -f "$GAMEDIR/pmhwdec/pmhwdec-cedard" ] && chmod +x "$GAMEDIR/pmhwdec/pmhwdec-cedard"   # libpmhwdec's Allwinner decoder, where the port ships it

$GPTOKEYB2 "ua_host" -c "$GAMEDIR/olija.ini" &   # exit hotkey only
# Select + Start: exitwatch.py reads the pad itself (python3)
command -v python3 >/dev/null && [ -f "$GAMEDIR/exitwatch.py" ] && python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" &
pm_platform_helper "$GAMEDIR/ua_host"

# ---- relógios: port_clocks.py (copiado sem mudança do port Infernax de terceiros). No RK3326 fixa DDR 666 MHz, GPU
# 520 MHz e CPU em performance; guarda térmica (>=82 °C GPU 400 + CPU volta ao máximo de antes, >=84 °C DDR 528, retoma
# abaixo de 78 °C após 45 s); ao sair devolve governadores e limites exatos. Nunca mexe em tensão.
# OLIJA_CLOCKS=0 (port.env ou ambiente) desliga.
clocks_on=0; clock_guard=
clocks_restore() {
  [ -n "$clock_guard" ] && $ESUDO kill "$clock_guard" 2>/dev/null; clock_guard=
  [ "$clocks_on" = 1 ] && $ESUDO python3 "$GAMEDIR/port_clocks.py" restore; clocks_on=0
}
if [ "${OLIJA_CLOCKS:-1}" = 1 ] && [ -f "$GAMEDIR/port_clocks.py" ] && command -v python3 >/dev/null; then
  $ESUDO python3 "$GAMEDIR/port_clocks.py" start && clocks_on=1
  if [ "$clocks_on" = 1 ]; then
    $ESUDO python3 "$GAMEDIR/port_clocks.py" guard $$ &
    clock_guard=$!
    trap 'clocks_restore; pmhwdec_restore; pm_message_end' EXIT
    trap 'exit 143' TERM INT HUP
  fi
fi

# the 32-bit libraries first (Knulli: /lib32, /usr/lib32)
LD_LIBRARY_PATH=/lib32:/usr/lib32${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH} ./ua_host "$GAMEDIR" </dev/null
echo "game exited ($?)"
clocks_restore

pm_finish
