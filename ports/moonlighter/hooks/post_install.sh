# Moonlighter: sourced after setup. Resolution follows the SoC and panel, independently of RAM.
ml_panel=${DISPLAY_WIDTH:-0},${DISPLAY_HEIGHT:-0}
case "$ml_panel" in
  0,*|*,0|*[!0-9,]*) ml_panel=$(cat /sys/class/graphics/fb0/virtual_size 2>/dev/null);;
esac
ml_a=${ml_panel%,*}; ml_b=${ml_panel#*,}
case "$ml_panel" in *,*) ;; *) ml_a=0; ml_b=0;; esac
case "$ml_a" in ''|*[!0-9]*) ml_a=0;; esac
case "$ml_b" in ''|*[!0-9]*) ml_b=0;; esac
if [ "$ml_a" -lt "$ml_b" ]; then ml_t=$ml_a; ml_a=$ml_b; ml_b=$ml_t; fi
if [ "$ml_a" -gt 0 ] && [ "$ml_b" -gt 0 ]; then
  ml_w=$ml_a; ml_h=$((ml_w * 9 / 16))
  if [ "$ml_h" -gt "$ml_b" ]; then ml_h=$ml_b; ml_w=$((ml_h * 16 / 9)); fi
  ml_w=$((ml_w / 2 * 2)); ml_h=$((ml_h / 2 * 2))
  ml_native_w=$ml_w; ml_native_h=$ml_h
  ml_compat=$(cat /proc/device-tree/compatible 2>/dev/null | tr '\000' '\n' || true)
  case "$ml_compat" in
    *rockchip,rk3326*)
      if [ "$ml_w" -ge 576 ] && [ "$ml_h" -ge 324 ]; then ml_w=576; ml_h=324; fi;;
    *)
      if [ "$ml_w" -gt 1024 ]; then ml_w=960; ml_h=540; fi;;
  esac

  moonlighter_default_options() {
    printf '\n[GAME]\nScreenshake=5\nRumble=1\nTextSpeed=1\nDifficulty=1\n\n[SCREEN]\nWidth=%s\nHeight=%s\nRefresh=60\nFullscreen=1\nVSync=1\n\n[MUSIC]\nMusicMuted=0\nSoundMuted=0\nGUIMuted=0\nDialogSounds=1\nMusicVolume=4\nSoundVolume=4\nGUIVolume=4\n' "$1" "$2"
  }

  ml_ini="$GAMEDIR/data/external/options.ini"
  ml_has_render_size=0
  if grep -Eq '^([^#]*[[:space:]])?UA_RENDER_SIZE=' "$GAMEDIR/port.env" 2>/dev/null; then
    ml_has_render_size=1
  fi
  # Migrate the exact old setup defaults. Keep files the game or player customized.
  if [ ! -f "$ml_ini" ] || { [ "$ml_w" -lt "$ml_native_w" ] && [ "$ml_native_w" -le 1024 ] && [ "$ml_has_render_size" = 0 ] &&
       cmp -s "$ml_ini" <(moonlighter_default_options "$ml_native_w" "$ml_native_h"); }; then
    mkdir -p "$GAMEDIR/data/external" || return 1
    moonlighter_default_options "$ml_w" "$ml_h" > "$ml_ini" || return 1
    echo "Moonlighter: options.ini at ${ml_w}x${ml_h} (panel ${ml_a}x${ml_b})"
  fi
  if [ "$ml_w" -lt "$ml_native_w" ] &&
     [ "$ml_has_render_size" = 0 ] &&
     awk -F= -v w="$ml_w" -v h="$ml_h" '
       { sub(/\r$/, "") }
       /^\[/ { screen = ($0 == "[SCREEN]") }
       screen && $1 == "Width" { width = $2 }
       screen && $1 == "Height" { height = $2 }
       END { exit !(width == w && height == h) }
     ' "$ml_ini"; then
    printf '\n# Default for this panel (%sx%s).\n[ -n "${UA_RENDER_SIZE+x}" ] || export UA_RENDER_SIZE=%sx%s\n' \
      "$ml_a" "$ml_b" "$ml_w" "$ml_h" >> "$GAMEDIR/port.env" || return 1
    echo "Moonlighter: render size ${ml_w}x${ml_h} (panel ${ml_a}x${ml_b})"
  fi
  unset -f moonlighter_default_options
else
  echo "Moonlighter: panel size unknown, options.ini left to the game"
fi
unset ml_ini ml_panel ml_a ml_b ml_t ml_w ml_h ml_native_w ml_native_h ml_compat ml_has_render_size
