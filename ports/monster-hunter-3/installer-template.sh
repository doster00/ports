#!/bin/bash
#
# MH3 RG52 Fix - Monster Hunter Tri (port by R36SPORTSBR) on the RG52 Mini, dArkOS.   v@FIXVER@  (10/11/2026)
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

FIXVER="@FIXVER@"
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
@LAUNCHER@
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
