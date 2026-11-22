#!/bin/bash
#
# MH3 RG52 Fix - Monster Hunter Tri (port by R36SPORTSBR) on the RG52 Mini, dArkOS.   v1.0  (10/11/2026)
#
# The port was made for the R36S. On the RG52 Mini (vertical 720x1280 panel, RK3562) it came out:
#   - turned on its side;                  - 4:3 with black bars, fixed at 640x480;
#   - CPU capped at 1.5 GHz;               - Spanish only (fixed in the launcher and in env.txt);
#   - A/B, X/Y, Start/Select and R/L vs RT/LT swapped;
#   - Select+Start not closing the game;   - leftovers in /tmp breaking the next start ("NANDOpenAsync failed"),
#     and the disc image looked for in /roms2 (the R36S's second card).
# This script replaces the port's launcher "Monster Hunter Tri.sh" with a fixed one (the original is kept as
# "Monster Hunter Tri.sh.orig-rg52fix") and repairs mh3/disc/rom.txt. It does not touch the game data and ships none.
#
# Use:    copy this file to /roms/tools and run it from the Tools menu of EmulationStation (or: bash "MH3 RG52 Fix.sh").
# Undo:   bash "MH3 RG52 Fix.sh" --undo   (or copy "Monster Hunter Tri.sh.orig-rg52fix" back over the launcher).
# Log:    /roms/mh3-rg52-fix.log
#
# What the fixed launcher does (all of it can be overridden in mh3/env.txt, one KEY=value per line):
#   rotation   uses the firmware's SDL3-on-SDL2 layer (/opt/sdl3-shim) when the panel is vertical.  MH3_SYSTEM_SDL=0/1
#   widescreen 16:9 render on wide screens (1280x720 on the RG52).                                   MH3_WIDESCREEN=0/1
#   resolution follows the screen, up to 720 high.                       MH3_SURFACE_SIZE=WxH   MH3_MAX_HEIGHT=540
#   CPU        no ceiling (the device's own maximum).                                                CPUMAX=<kHz>
#   language   the system's if the game has it (en fr de it es), else English.                       MH3_LANGUAGE=<code>
#   buttons    the 3 swaps above.                       MH3_SWAP_AB=0   MH3_SWAP_START=0   MH3_SWAP_TRIG=0
#   exit       Select+Start closes the game (dArkOS killer_daemon + the port's own mh3exit).
# Higher resolution costs speed: if it is slow, MH3_MAX_HEIGHT=540 (or MH3_WIDESCREEN=0) in mh3/env.txt.

FIXVER="1.0"
LOG=/roms/mh3-rg52-fix.log
LAUNCHER="Monster Hunter Tri.sh"
SUFFIX=orig-rg52fix
MODE=install
[ "$1" = "--undo" ] && MODE=undo

if [ "$(id -u)" = 0 ]; then ESUDO=""; else ESUDO="sudo"; fi

# --- screen output (Tools menu runs this without a terminal) ---------------------------------------------
if [ -z "$MH3FIX_QUIET" ]; then
  $ESUDO chmod 666 /dev/tty1 2>/dev/null
  exec > >(tee -a "$LOG" | tee /dev/tty1) 2>&1
  printf "\033c" > /dev/tty1
else
  exec > >(tee -a "$LOG") 2>&1
fi
echo "=== MH3 RG52 Fix v$FIXVER ($MODE) - $(date) ==="

finish() { echo; echo "$1"; [ -z "$MH3FIX_QUIET" ] && sleep 10; exit "${2:-0}"; }
die() { echo; echo "STOPPED: $1"; echo "Nothing was changed."; [ -z "$MH3FIX_QUIET" ] && sleep 12; exit 1; }

# --- checks ------------------------------------------------------------------------------------------------
if [ -z "$MH3FIX_ANYDEVICE" ]; then
  grep -q '^DEVICE=rg52mini' /etc/darkos-release 2>/dev/null || die "this fix is only for the RG52 Mini (dArkOS)."
fi

# --- find the port -------------------------------------------------------------------------------------------
HERE="$(cd "$(dirname "$0")" && pwd)"
PORT=""
for root in ${MH3FIX_PORTS:-/roms/ports /roms2/ports /roms/PORTS /roms/Ports "$HERE"}; do
  if [ -f "$root/$LAUNCHER" ] && [ -d "$root/mh3" ]; then PORT="$root"; break; fi
done
[ -n "$PORT" ] || die "Monster Hunter Tri was not found (looked for \"$LAUNCHER\" + the folder mh3 in /roms/ports)."
F="$PORT/$LAUNCHER"
echo "Port: $PORT"

# --- undo ----------------------------------------------------------------------------------------------------
if [ "$MODE" = undo ]; then
  [ -f "$F.$SUFFIX" ] || die "no backup ($LAUNCHER.$SUFFIX) next to the launcher."
  cat "$F.$SUFFIX" > "$F" || die "could not restore the launcher."
  rm -f "$F.$SUFFIX"
  if [ -f "$PORT/mh3/env.txt.$SUFFIX" ]; then cat "$PORT/mh3/env.txt.$SUFFIX" > "$PORT/mh3/env.txt"; rm -f "$PORT/mh3/env.txt.$SUFFIX"; fi
  finish "Original launcher restored. (mh3/disc/rom.txt was left as it is now.)"
fi

# --- what launcher is there -----------------------------------------------------------------------------------------
CUR=""
if grep -q 'RG52 Mini fix v' "$F"; then
  CUR="$(sed -n 's/^# RG52 Mini fix v\([0-9.]*\).*/\1/p' "$F" | head -n 1)"
  [ "$CUR" = "$FIXVER" ] && finish "Already installed (v$CUR). Nothing to do. To undo: bash \"MH3 RG52 Fix.sh\" --undo"
  echo "Found the fix v$CUR: updating to v$FIXVER."
elif grep -q 'Monster Hunter Tri - R36S (dArkOS)' "$F"; then
  echo "Found the group's original launcher."
else
  die "\"$LAUNCHER\" is not the R36SPORTSBR launcher this fix was made for (so it is not replaced)."
fi

# --- write the fixed launcher (checked before it replaces anything) -------------------------------------------------
NEW="$(mktemp /tmp/mh3fix.XXXXXX)" || die "no room in /tmp."
cat > "$NEW" <<'MH3_RG52_LAUNCHER_EOF'
#!/bin/bash
# RG52 Mini fix v1.0 (10/11/2026): rotation, dynamic resolution/widescreen/language/CPU, buttons, exit combo, /tmp per user
# Monster Hunter Tri - R36S (dArkOS)  v1.0
# Este script va en /roms/ports ; los datos en /roms/ports/mh3
# Archivos opcionales dentro de mh3/:
#   diagnostico.txt  (vacio) -> guarda siempre log.txt con todo el detalle
#   sin_menu.txt     con un 1 -> no abre el menu (usa los ultimos ajustes)
#   env.txt          lineas CLAVE=valor extra (p. ej. CPUMAX=1200000)
# Sin diagnostico.txt solo se escribe log.txt si el juego falla.
HERE="$(cd "$(dirname "$0")" && pwd)"
GAMEDIR="$HERE/mh3"
cd "$GAMEDIR" || exit 1
DIAG=0; [ -f "$GAMEDIR/diagnostico.txt" ] && DIAG=1
TMPLOG=/tmp/mh3-run-$(id -u).log
exec > "$TMPLOG" 2>&1
if [ "$(id -u)" = 0 ]; then ESUDO=""; else ESUDO="sudo"; fi
read1() { [ -f "$GAMEDIR/$1" ] && tr -d '\r\n ' < "$GAMEDIR/$1"; }
finish_log() {
  if [ "$DIAG" = 1 ] || { [ -n "$RC" ] && [ "$RC" != 0 ] && [ "$RC" != 143 ]; }; then
    [ -f log.txt ] && cp log.txt log.prev.txt; cp "$TMPLOG" log.txt
  fi
}

export SDL_VIDEODRIVER=kmsdrm
# render surface: "auto" (default) is worked out below from the screen; env.txt may set WxH to force it
MH3_SURFACE_SIZE=${MH3_SURFACE_SIZE:-auto}
MH3_WIDESCREEN=${MH3_WIDESCREEN:-auto}   # auto = 16:9 on a wide screen, see "dynamic widescreen" below
export MH3_FRAME_LIMIT=off
MH3_LANGUAGE=${MH3_LANGUAGE:-auto}   # auto: see "dynamic language" below
export MH3_ONLINE_SERVER=mh3sp.com
# SDL3 elegiria por defecto el libEGL.so.1 de Mesa, que no funciona con la GPU Mali de la R36S.
export SDL_EGL_LIBRARY="${SDL_EGL_LIBRARY:-libmali.so.1}"
export SDL_OPENGL_LIBRARY="${SDL_OPENGL_LIBRARY:-libmali.so.1}"
# >>> RG52 Mini rotation fix (vertical panel 720x1280)
# MH3 has its own SDL3 built in, which does not know the panel is vertical: the picture comes out
# on its side. The firmware ships an SDL3-on-SDL2 shim (/opt/sdl3-shim) and its SDL2 turns the
# picture; SDL3_DYNAMIC_API makes the built-in SDL3 use it. MH3_SYSTEM_SDL=1 forces it on, 0 off.
SYSSDL=${MH3_SYSTEM_SDL:-auto}
if [ "$SYSSDL" = auto ]; then
  SYSSDL=0
  read -r FBW FBH <<< "$(tr ',' ' ' </sys/class/graphics/fb0/virtual_size 2>/dev/null)"
  if [ "${FBW:-0}" -gt 0 ] 2>/dev/null && [ "${FBH:-0}" -gt "${FBW:-0}" ] 2>/dev/null; then SYSSDL=1; fi
fi
if [ "$SYSSDL" = 1 ] && [ -f /opt/sdl3-shim/lib/libSDL3.so.0 ]; then
  export SDL3_DYNAMIC_API=/opt/sdl3-shim/lib/libSDL3.so.0
  export SDL3SHIM_SDL2_LIB=/usr/lib/aarch64-linux-gnu/libSDL2-2.0.so.0
  # the SDL3 here is the SDL2-backed build: its video driver is "sdl2" (it has no kmsdrm of its own);
  # the real display work is done by the system SDL2, which is told to use kmsdrm (and rotates the panel)
  export SDL_VIDEODRIVER=sdl2
  export SDL3SHIM_SDL2_VIDEODRIVER=kmsdrm
  # Buttons: the firmware's controller db is laid out the Nintendo way for the SDL2 world, while the SDL3
  # shim and this game read it the Xbox way, so these pairs came out swapped in the game (Bruno, 10/11/2026):
  #   A<->B and X<->Y (MH3_SWAP_AB), Start<->Select (MH3_SWAP_START: the game's menu opened on Select),
  #   shoulders<->triggers (MH3_SWAP_TRIG: R/L came out as RT/LT).
  # Each is on by default; 0 in mh3/env.txt turns that pair off.
  PADPAIRS=""
  [ "${MH3_SWAP_AB:-1}" != 0 ] && PADPAIRS="$PADPAIRS a:b x:y"
  [ "${MH3_SWAP_START:-1}" != 0 ] && PADPAIRS="$PADPAIRS start:back"
  [ "${MH3_SWAP_TRIG:-1}" != 0 ] && PADPAIRS="$PADPAIRS leftshoulder:lefttrigger rightshoulder:righttrigger"
  if [ -n "$PADPAIRS" ] && [ -f /opt/inttools/gamecontrollerdb.txt ]; then
    PADNAME="$(awk '/^N: Name=/{n=$0} /^H: Handlers=.*js0/{print n; exit}' /proc/bus/input/devices 2>/dev/null | sed 's/^N: Name="//; s/"$//')"
    if [ -n "$PADNAME" ]; then
      SWAPMAP="$(python3 - "$PADNAME" $PADPAIRS <<'SWAPPY'
import sys
name = sys.argv[1]
pairs = {}
for pr in sys.argv[2:]:
    a, b = pr.split(":")
    pairs[a] = b
    pairs[b] = a
for line in open("/opt/inttools/gamecontrollerdb.txt", errors="ignore"):
    f = line.strip().split(",")
    if len(f) > 3 and f[1] == name:
        m = dict(x.split(":", 1) for x in f[2:] if ":" in x)
        out = f[:2]
        for x in f[2:]:
            k = x.split(":", 1)[0]
            out.append(k + ":" + m[pairs[k]] if k in pairs and pairs[k] in m else x)
        print(",".join(out))
        break
SWAPPY
)"
      [ -n "$SWAPMAP" ] && export SDL_GAMECONTROLLERCONFIG="$SWAPMAP"
      echo "[launcher] pad '$PADNAME' remapped (${PADPAIRS# }): ${SWAPMAP:+yes}"
    fi
  fi
  export SDL_GAMECONTROLLERCONFIG_FILE="${SDL_GAMECONTROLLERCONFIG_FILE:-/opt/inttools/gamecontrollerdb.txt}"
fi
# <<< RG52 Mini rotation fix
MH3_LAUNCH_ARGS=""; CPUMAX=auto   # was fixed at 1512000 (the R36S top); see "dynamic CPU ceiling" below
[ -f "$GAMEDIR/env.txt" ] && while IFS= read -r l; do case "$l" in ''|'#'*) ;; *=*) export "$(echo "$l" | tr -d '\r')";; esac; done < "$GAMEDIR/env.txt"
[ "$DIAG" = 1 ] && export SDL_LOGGING="video=debug"

# Librerias propias: solo las que la consola NO tiene (graficos siempre del sistema)
LIBTMP=/tmp/mh3-libs-$(id -u); rm -rf "$LIBTMP"; mkdir -p "$LIBTMP"
LDCACHE="$(/sbin/ldconfig -p 2>/dev/null || ldconfig -p 2>/dev/null)"
if [ -d "$GAMEDIR/libs.aarch64" ]; then
  for f in "$GAMEDIR"/libs.aarch64/*; do
    [ -f "$f" ] || continue
    b="$(basename "$f")"
    case "$LDCACHE" in *" $b "*) ;; *) cp -f "$f" "$LIBTMP/" ;; esac
  done
fi
export LD_LIBRARY_PATH="$LIBTMP${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

$ESUDO chmod 666 /dev/dri/card0 /dev/dri/renderD128 /dev/mali0 /dev/fb0 /dev/input/* /dev/tty1 2>/dev/null
[ -x ./mh3exit ] || chmod +x ./mh3exit ./mh3menu ./MH3 2>/dev/null

# ---- Menu en pantalla ----
EXITPID=""
if [ -f ./mh3menu ] && [ "$(read1 sin_menu.txt)" != 1 ]; then
  [ -x ./mh3exit ] && { ./mh3exit 1.5 mh3menu & EXITPID=$!; }
  ./mh3menu "$GAMEDIR"; MRC=$?
  [ -n "$EXITPID" ] && kill "$EXITPID" 2>/dev/null; EXITPID=""
  case "$MRC" in
    0) ;;
    3|143) printf "\033c" > /dev/tty1 2>/dev/null; finish_log; exit 0 ;;
    *) echo "AVISO: el menu fallo (codigo $MRC); se arranca con los ajustes por defecto" ;;
  esac
  sleep 1
fi
WANT_SURF="$MH3_SURFACE_SIZE"      # env.txt / environment choice, before mh3menu's launch.env overwrites it
WANT_CPU="$CPUMAX"                  # same for the CPU ceiling
WANT_WS="$MH3_WIDESCREEN"               # and for widescreen
WANT_LANG="$MH3_LANGUAGE"              # and for the language
[ -f "$GAMEDIR/launch.env" ] && . "$GAMEDIR/launch.env"
[ -n "${SWAPMAP:-}" ] && export SDL_GAMECONTROLLERCONFIG="$SWAPMAP"   # launch.env (written by mh3menu for another pad) must not undo the remap
# >>> dynamic widescreen (was fixed off: 4:3 picture with black bars on a 16:9 screen)
# MH3_WIDESCREEN=0/1 in mh3/env.txt forces it; else a "widescreen=0/1" line in menu.cfg (mh3menu's
# Widescreen row) is respected; else it is on when the screen, as seen, is 3:2 or wider.
case "$WANT_WS" in
  0|1) MH3_WIDESCREEN="$WANT_WS" ;;
  *)
    MENU_WS="$(sed -n 's/^widescreen=//p' "$GAMEDIR/menu.cfg" 2>/dev/null | tr -d '[:space:]' | head -n 1)"
    case "$MENU_WS" in
      0|1) MH3_WIDESCREEN="$MENU_WS" ;;
      *)
        read -r WFW WFH <<< "$(tr ',' ' ' </sys/class/graphics/fb0/virtual_size 2>/dev/null)"
        MH3_WIDESCREEN=0
        if [ "${WFW:-0}" -gt 0 ] 2>/dev/null && [ "${WFH:-0}" -gt 0 ] 2>/dev/null; then
          if [ "$WFH" -gt "$WFW" ]; then WLW=$WFH; WLH=$WFW; else WLW=$WFW; WLH=$WFH; fi
          [ $(( WLW * 100 / WLH )) -ge 150 ] && MH3_WIDESCREEN=1
        fi ;;
    esac ;;
esac
export MH3_WIDESCREEN
# <<< dynamic widescreen
# >>> dynamic language (was fixed to Spanish: the group that made the package speaks it)
# The European disc has en, fr, de, it and es. MH3_LANGUAGE=<code> in mh3/env.txt forces one; else the
# "idioma=" line of menu.cfg (mh3menu's language row); else the system language if the game has it;
# else English.
case "$WANT_LANG" in
  en|fr|de|it|es) MH3_LANGUAGE="$WANT_LANG" ;;
  *)
    MENU_LANG="$(sed -n 's/^idioma=//p' "$GAMEDIR/menu.cfg" 2>/dev/null | tr -d '[:space:]' | head -n 1)"
    case "$MENU_LANG" in
      en|fr|de|it|es) MH3_LANGUAGE="$MENU_LANG" ;;
      *)
        SYSLANG="$(printf '%s' "${LC_ALL:-${LC_MESSAGES:-${LANG:-en}}}" | cut -c1-2)"
        case "$SYSLANG" in fr|de|it|es) MH3_LANGUAGE="$SYSLANG" ;; *) MH3_LANGUAGE=en ;; esac ;;
    esac ;;
esac
export MH3_LANGUAGE
echo "[launcher] language $MH3_LANGUAGE (asked: $WANT_LANG)"
# <<< dynamic language
# >>> dynamic render size (was fixed at 640x480)
# mh3menu rewrites MH3_SURFACE_SIZE=640x480 into launch.env on every run, so it is decided here, after it.
# MH3_SURFACE_SIZE=WxH in mh3/env.txt forces a size. "auto": height = the screen's height (as the game is
# seen, i.e. after the panel rotation), capped by MH3_MAX_HEIGHT (default 720); width = 4:3, or 16:9 when
# widescreen is on. A 640x480 screen (R36S) still gives 640x480; the RG52 Mini (1280x720 seen) gives 960x720
# (1280x720 with widescreen).
case "$WANT_SURF" in
  [0-9]*x[0-9]*) MH3_SURFACE_SIZE="$WANT_SURF" ;;
  *)
    read -r FBW FBH <<< "$(tr ',' ' ' </sys/class/graphics/fb0/virtual_size 2>/dev/null)"
    if [ "${FBW:-0}" -gt 0 ] 2>/dev/null && [ "${FBH:-0}" -gt 0 ] 2>/dev/null; then
      if [ "$FBH" -gt "$FBW" ]; then SH=$FBW; else SH=$FBH; fi     # a vertical panel is seen turned: short side = height
      MAXH="${MH3_MAX_HEIGHT:-720}"
      [ "$SH" -gt "$MAXH" ] && SH="$MAXH"
      SH=$(( SH / 2 * 2 ))
      if [ "${MH3_WIDESCREEN:-0}" = 1 ]; then SW=$(( SH * 16 / 9 / 2 * 2 )); else SW=$(( SH * 4 / 3 / 2 * 2 )); fi
      MH3_SURFACE_SIZE="${SW}x${SH}"
    else
      MH3_SURFACE_SIZE=640x480
    fi ;;
esac
export MH3_SURFACE_SIZE
echo "[launcher] render surface $MH3_SURFACE_SIZE (asked: $WANT_SURF)"
# <<< dynamic render size
# >>> dynamic CPU ceiling (was fixed at 1512000 kHz, the R36S top; the RG52 Mini goes to 2016000)
# CPUMAX=<kHz> in mh3/env.txt forces a ceiling; 0 or "auto" leaves the CPU alone, at the device's own maximum.
# mh3menu always writes CPUMAX='1512000' into launch.env, so that value counts as "not chosen"; any other
# value picked in its Max CPU row is respected.
MENU_CPU="$CPUMAX"
case "$WANT_CPU" in
  [1-9]*) CPUMAX="$WANT_CPU" ;;
  *) case "$MENU_CPU" in [1-9]*) [ "$MENU_CPU" != 1512000 ] && CPUMAX="$MENU_CPU" || CPUMAX=0 ;; *) CPUMAX=0 ;; esac ;;
esac
CPUHW="$(cat /sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq 2>/dev/null)"
if [ "${CPUHW:-0}" -gt 0 ] 2>/dev/null && [ "$CPUMAX" -ge "$CPUHW" ] 2>/dev/null; then CPUMAX=0; fi   # no cap above the hardware max
echo "[launcher] CPU ceiling ${CPUMAX} kHz (0 = none; hardware max ${CPUHW:-?}; asked: $WANT_CPU, menu: $MENU_CPU)"
# <<< dynamic CPU ceiling

# ---- CPU: techo de frecuencia (0 = no tocar) ----
CPUF=/sys/devices/system/cpu/cpu0/cpufreq
OLDMAX="$(cat $CPUF/scaling_max_freq 2>/dev/null)"
if [ -n "$CPUMAX" ] && [ "$CPUMAX" != 0 ] && [ "$CPUMAX" != "$OLDMAX" ]; then
  echo "$CPUMAX" | $ESUDO tee $CPUF/scaling_max_freq >/dev/null 2>&1
else OLDMAX=""; fi

# ---- Partidas: imagen ext4 (la SD es exFAT y no admite xattr) ----
SAVE=/tmp/mh3-nand-$(id -u); MOUNTED=0
[ ! -f nand.img ] && [ -f nand.img.gz ] && gunzip -c nand.img.gz > nand.img.tmp && mv nand.img.tmp nand.img
if [ -f nand.img ]; then
  mkdir -p "$SAVE"
  # a run that did not end cleanly (power loss, kill -9) can leave nand.img mounted: stale mount, "NANDOpenAsync failed"
  mountpoint -q "$SAVE" 2>/dev/null && $ESUDO umount "$SAVE" 2>/dev/null
  if $ESUDO mount -o loop nand.img "$SAVE"; then
    $ESUDO chown -R "$(id -u):$(id -g)" "$SAVE"; MOUNTED=1; export MH3_USER_DIR="$SAVE"
  else echo "AVISO: no se pudo montar nand.img"; fi
fi
SYNCPID=""; [ $MOUNTED = 1 ] && { ( while :; do sleep 15; sync; done ) >/dev/null 2>&1 & SYNCPID=$!; }
[ -x ./mh3exit ] && { ./mh3exit 1.5 MH3 & EXITPID=$!; }

# dArkOS exit hotkey: Select+Start. killer_daemon (mapped for this pad) kills the process named in KILLIT.
# mh3exit above is the port's own version of the same thing; either one closes the game.
echo "VAR=MH3" > /home/ark/.config/KILLIT 2>/dev/null
$ESUDO systemctl restart killer_daemon.service 2>/dev/null
T0=$(date +%s)
./MH3 $MH3_LAUNCH_ARGS; RC=$?
$ESUDO systemctl stop killer_daemon.service 2>/dev/null
echo "[launcher] MH3 termino con status=$RC tras $(( $(date +%s) - T0 )) s"

[ -n "$EXITPID" ] && kill "$EXITPID" 2>/dev/null
[ -n "$SYNCPID" ] && kill "$SYNCPID" 2>/dev/null
sync
[ $MOUNTED = 1 ] && $ESUDO umount "$SAVE"
[ -n "$OLDMAX" ] && echo "$OLDMAX" | $ESUDO tee $CPUF/scaling_max_freq >/dev/null 2>&1
printf "\033c" > /dev/tty1 2>/dev/null
finish_log
MH3_RG52_LAUNCHER_EOF
bash -n "$NEW" 2>/dev/null || { rm -f "$NEW"; die "the new launcher did not pass its syntax check (damaged copy of this script?)."; }
grep -q "RG52 Mini fix v$FIXVER" "$NEW" || { rm -f "$NEW"; die "damaged copy of this script (version mark missing)."; }

[ -z "$CUR" ] && { cp -p "$F" "$F.$SUFFIX" || { rm -f "$NEW"; die "could not make the backup."; }; echo "Backup: $LAUNCHER.$SUFFIX"; }
cat "$NEW" > "$F" || { rm -f "$NEW"; die "could not write the launcher."; }
rm -f "$NEW"
chmod 755 "$F" 2>/dev/null
echo "Launcher installed."

# --- the disc image: the group's package looks for it in /roms2 (the R36S's second card) ------------------------------
DISC="$PORT/mh3/disc/rom.txt"
if [ -f "$DISC" ]; then
  WANT="$(head -n 1 "$DISC" | tr -d '\r')"
  if [ -f "$WANT" ]; then
    echo "Disc image: $WANT (ok)"
  else
    FOUND=""
    for d in "$PORT/mh3" /roms /roms2 "$PORT"; do
      for f in "$d"/*.rvz "$d"/*.RVZ "$d"/*.wia "$d"/*.iso; do [ -f "$f" ] && FOUND="$f" && break 2; done
    done
    if [ -n "$FOUND" ]; then
      printf '%s\n%s\n' "$FOUND" "$(stat -c %s "$FOUND")" > "$DISC"
      echo "Disc image: it was set to $WANT (not here); now $FOUND"
    else
      echo "WARNING: the disc image ($WANT) is not on this device."
      echo "         Copy the game's .rvz to $PORT/mh3/rom.rvz, then run this again."
    fi
  fi
else
  echo "Note: $DISC not found (run \"MH3 Importar ROM.sh\" if the game asks for its data)."
fi

# --- env.txt: the package fixes the language to Spanish --------------------------------------------------------------------
ENV="$PORT/mh3/env.txt"
if [ -f "$ENV" ] && grep -q '^MH3_LANGUAGE=es[[:space:]]*$' "$ENV"; then
  [ -f "$ENV.$SUFFIX" ] || cp -p "$ENV" "$ENV.$SUFFIX"
  sed -i 's/^MH3_LANGUAGE=es[[:space:]]*$/# MH3_LANGUAGE=es   (commented by MH3 RG52 Fix: the launcher now picks the language; set it here to force one: en fr de it es)/' "$ENV"
  echo "env.txt: the fixed Spanish language was switched to automatic."
fi

# --- leftovers of earlier runs that break the next start ------------------------------------------------------------------
for m in /tmp/mh3-nand /tmp/mh3-nand-*; do mountpoint -q "$m" 2>/dev/null && $ESUDO umount "$m" 2>/dev/null; done
$ESUDO rm -rf /tmp/mh3-libs /tmp/mh3-libs-* /tmp/mh3-nand /tmp/mh3-nand-* /tmp/mh3-run.log /tmp/mh3-run-*.log 2>/dev/null

[ -f /opt/sdl3-shim/lib/libSDL3.so.0 ] || echo "WARNING: /opt/sdl3-shim is missing in this firmware: the picture will stay turned (update dArkOS)."
finish "Done. Open Monster Hunter Tri from Ports. If it is slow: MH3_MAX_HEIGHT=540 in mh3/env.txt."
