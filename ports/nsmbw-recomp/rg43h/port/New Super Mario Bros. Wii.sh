#!/bin/bash
# New Super Mario Bros. Wii (recompilação estática, WiiCompiled) para RG43H (RK3562, dArkOS).
# Registra sonda + log do jogo em nsmbw/log.txt. Sair: segurar SELECT+START.
# Renderizador: vgx (GLES, padrão se nsmbw/WiiCompiled.vgx existir) ou dawn (aurora/Dawn via Vulkan):
# NSMBW_RENDERER=dawn em nsmbw/port.env volta à versão antiga.
GAMEDIR="$(cd "$(dirname "$0")/nsmbw" && pwd)"
LOG="$GAMEDIR/log.txt"
cd "$GAMEDIR" || exit 1
exec > "$LOG" 2>&1
echo "[nsmbw] $(date) inicio"

# exFAT perde o +x
chmod +x "$GAMEDIR/WiiCompiled" "$GAMEDIR/WiiCompiled.vgx" "$GAMEDIR/tools/"* 2>/dev/null

NSMBW_RENDERER=""
[ -f "$GAMEDIR/port.env" ] && NSMBW_RENDERER="$(sed -n 's/^\(export \)\{0,1\}NSMBW_RENDERER=\(.*\)/\2/p' "$GAMEDIR/port.env" | tr -d '"' | tail -1)"
if [ -z "$NSMBW_RENDERER" ]; then
  [ -f "$GAMEDIR/WiiCompiled.vgx" ] && NSMBW_RENDERER=vgx || NSMBW_RENDERER=dawn
fi
if [ "$NSMBW_RENDERER" = vgx ]; then BIN="$GAMEDIR/WiiCompiled.vgx"; else BIN="$GAMEDIR/WiiCompiled"; fi
echo "[nsmbw] renderizador: $NSMBW_RENDERER ($BIN)"

# ---- sonda do aparelho ----
echo "[sonda] kernel: $(uname -r)  glibc: $(ldd --version 2>&1 | head -1)"
echo "[sonda] dtb: $(tr -d '\0' < /proc/device-tree/model 2>/dev/null)"
free -m | sed 's/^/[sonda] /'
for c in /sys/class/drm/card*-*; do
  [ -f "$c/status" ] && echo "[sonda] $(basename "$c"): $(cat "$c/status") modos: $(tr '\n' ' ' < "$c/modes" 2>/dev/null)"
done
ls -la /usr/lib/aarch64-linux-gnu/ 2>/dev/null | grep -i -E "vulkan|mali|libEGL|libGLES|libgbm" | sed 's/^/[sonda] /'
ls /usr/share/vulkan/icd.d /etc/vulkan/icd.d 2>/dev/null | sed 's/^/[sonda] icd: /'
cat /usr/share/vulkan/icd.d/*.json /etc/vulkan/icd.d/*.json 2>/dev/null | sed 's/^/[sonda] /'
ls /dev/input/ | tr '\n' ' ' | sed 's/^/[sonda] input: /'; echo
grep -H . /sys/class/input/event*/device/name 2>/dev/null | sed 's/^/[sonda] /'

if [ "$NSMBW_RENDERER" = dawn ]; then
  # ---- libvulkan real (a ponte fica na frente) ----
  for p in /usr/lib/aarch64-linux-gnu/libvulkan.so.1 /usr/lib/libvulkan.so.1 \
           /usr/lib/aarch64-linux-gnu/libmali.so /usr/lib/libmali.so; do
    [ -e "$p" ] && { export VKBRIDGE_REAL="$p"; break; }
  done
  echo "[nsmbw] VKBRIDGE_REAL=$VKBRIDGE_REAL"
  LIBDIR="$GAMEDIR/libs"
else
  # vgx: GLES/EGL do sistema pelo SDL3 (KMSDRM); nada de ponte Vulkan nem libX11 falsa
  LIBDIR="$GAMEDIR/libs-vgx"
  mkdir -p "$LIBDIR"
fi
echo "[nsmbw] ldd:"; LD_LIBRARY_PATH="$LIBDIR" ldd "$BIN" 2>&1 | sed 's/^/  /'

# ---- controles: usa o mapeamento do PortMaster se houver ----
for ctl in /opt/system/Tools/PortMaster/control.txt /roms/ports/PortMaster/control.txt; do
  if [ -f "$ctl" ]; then
    PM_DIR="$(dirname "$ctl")"
    source "$ctl" >/dev/null 2>&1 && get_controls >/dev/null 2>&1
    echo "[nsmbw] controles via $ctl"
    break
  fi
done
# (sem SDL_GAMECONTROLLERCONFIG_FILE: com ele o A e o B ficavam trocados; o get_controls basta)

# ---- ambiente do jogo ----
export LD_LIBRARY_PATH="$LIBDIR:$LD_LIBRARY_PATH"
export WIICOMPILED_DATA_DIR="$GAMEDIR/data"
export NSMBW_NO_UPDATE_CHECK=1
# O cache do disco inteiro em RAM passou de 1 GB no RG43H (2 GB) e encostou no limite: desligado.
export NSMBW_NO_DVD_PRELOAD=1
# Pré-aquecimento LIGADO: sem ele o cache de pipelines do Vulkan nunca é gravado e o Mali recompila
# os shaders a cada abertura (a abertura caiu de 56 para ~22 fps). Com o disco fora da RAM, cabe:
# ~1 GB. Para desligar num teste: AURORA_PREWARM=off.
# Dicas de botão sempre no estilo controle (as teclas de volume viram "teclado" e trocariam as dicas).
export NSMBW_PROMPTS=pad

if [ "$NSMBW_RENDERER" = vgx ]; then
  # O menu Settings do runtime precisa de ImGui, que a versão vgx não tem: os menus ficam como no disco.
  export NSMBW_NO_MENU_PATCH=1
fi
export NSMBW_LOG_FPS=1
export VKBRIDGE_LOG=1
export SDL_VIDEO_DRIVER=kmsdrm
export SDL_AUDIO_DRIVER=alsa
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"   # ajustes do teste (VKBRIDGE_ROTATE etc.)

# Tamanho do painel (o primeiro modo do conector ligado; 640x480 no R36S, 1024x768 no RG43H)
PANEL_W=1024; PANEL_H=768; PANEL_CONNECTOR=""
for c in /sys/class/drm/card*-*; do
  if [ "$(cat "$c/status" 2>/dev/null)" = connected ]; then
    PANEL_CONNECTOR="${c##*/}"
    m="$(head -1 "$c/modes" 2>/dev/null)"
    case "$m" in *x*) PANEL_W="${m%%x*}"; PANEL_H="${m#*x}"; PANEL_H="${PANEL_H%%[!0-9]*}";; esac
    break
  fi
done
echo "[nsmbw] painel fisico ${PANEL_W}x${PANEL_H} ($PANEL_CONNECTOR)"
ROTATION_SO=""
# Use o shim somente no painel DSI 720x1280 e no caminho GLES.
if [ "$NSMBW_RENDERER" = vgx ] && [ "$SDL_VIDEO_DRIVER" = kmsdrm ] &&
   [ "${RG52ROT:-1}" != 0 ] && [[ "$PANEL_CONNECTOR" == card*-DSI-* ]] &&
   [ "$PANEL_W" = 720 ] && [ "$PANEL_H" = 1280 ]; then
  EXTERNAL_DISPLAY=0
  for c in /sys/class/drm/card*-*; do
    [[ "${c##*/}" == card*-DSI-* ]] && continue
    [ "$(cat "$c/status" 2>/dev/null)" = connected ] && EXTERNAL_DISPLAY=1
  done
  if [ "$EXTERNAL_DISPLAY" = 0 ]; then
    ROTATION_SO="$GAMEDIR/tools/rg52rot.so"
    if [ -r "$ROTATION_SO" ]; then
      PANEL_W=1280
      PANEL_H=720
      export RG52ROT_DIR="${RG52ROT_DIR:-270}"
      echo "[nsmbw] VGX: 720x1280 fisico -> 1280x720 logico, $RG52ROT_DIR graus"
    else
      ROTATION_SO=""
      echo "[nsmbw] painel vertical: tools/rg52rot.so ausente"
    fi
  fi
fi

# Config.toml: janela do tamanho do painel, sem rede nem Discord. Na primeira vez (sem Config.toml) ele é
# criado com o disco em nsmbw/game, battery saver, proporção adaptativa e os botões no esquema do SNES
# (pular B/A, correr Y/X, giro no ombro direito, bolha no esquerdo; nomes = posições físicas).
CFG="$HOME/.local/share/WiiCompiled/Config.toml"
if [ ! -f "$CFG" ]; then
  mkdir -p "$(dirname "$CFG")"
  cat > "$CFG" <<EOF
[video]
battery_saver = true
widescreen = false
force_16_9 = false
aspect_mode = 2
frame_interpolation_fps = 0
window_width = $PANEL_W
window_height = $PANEL_H

[controller]
a = "south,east"
b = "west"
x = "north"
y = "left_shoulder"
start = "start"
z = "right_shoulder"
l = "unmapped"
r = "unmapped"
up = "dpad_up"
down = "dpad_down"
left = "dpad_left"
right = "dpad_right"
tilt_left = "unmapped"
tilt_right = "unmapped"

[network]
enabled = false

[discord]
enabled = false

[paths]
dvd_root = "$GAMEDIR/game"
EOF
  echo "[nsmbw] Config.toml criado"
fi
if [ -f "$CFG" ]; then
  sed -i -e "s/^window_width = .*/window_width = $PANEL_W/" -e "s/^window_height = .*/window_height = $PANEL_H/" "$CFG"
  # O disco: sempre o desta pasta (o cartão pode ter sido trocado de aparelho)
  if grep -q '^dvd_root = ' "$CFG"; then
    sed -i "s|^dvd_root = .*|dvd_root = \"$GAMEDIR/game\"|" "$CFG"
  else
    grep -q '^\[paths\]' "$CFG" || printf '\n[paths]\n' >> "$CFG"
    sed -i "/^\[paths\]/a dvd_root = \"$GAMEDIR/game\"" "$CFG"
  fi
  # Interpolação de quadros (menu Settings) cria quadros extras: no RG43H derruba o jogo pela metade.
  sed -i -e 's/^frame_interpolation_fps = .*/frame_interpolation_fps = 0/' "$CFG"
  # Battery Saver: desenha 1 imagem a cada 2 quadros de lógica (30 imagens, jogo a 60): ligado por padrão
  # na primeira vez; depois vale o que o jogador escolher no menu.
  grep -q '^battery_saver' "$CFG" || sed -i '/^\[video\]/a battery_saver = true' "$CFG"
  awk 'BEGIN{s=""} /^\[/{s=$0} (s=="[network]"||s=="[discord]") && /^enabled = /{$0="enabled = false"} {print}' "$CFG" > "$CFG.tmp" && mv "$CFG.tmp" "$CFG"
  if [ "$NSMBW_RENDERER" = vgx ]; then
    # Proporção adaptativa (Fill): a imagem toma o formato da tela, 16:9 num console 16:9, 4:3 cheio num 4:3
    # (a versão vgx estende o Fill do runtime para telas mais estreitas que 16:9).
    sed -i 's/^aspect_mode = .*/aspect_mode = 2/' "$CFG"
  fi
fi
mkdir -p "$WIICOMPILED_DATA_DIR"

command -v perfmax >/dev/null && sudo perfmax 2>/dev/null

# No RK3326, "firmware" deixa o limite de CPU a cargo do sistema durante o teste.
CPUMAX_ANTES=""
CPU_FREQ_DIR=""
SOC_TEMP=""
if tr -d '\0' < /proc/device-tree/compatible 2>/dev/null | grep -q rk3326; then
  export NSMBW_NO_REVERB="${NSMBW_NO_REVERB:-1}"
  CPU_FREQ_DIR=/sys/devices/system/cpu/cpu0/cpufreq
  CPU_LIMIT="${NSMBW_CPU_LIMIT:-kernel}"
  case "$CPU_LIMIT" in
    kernel)
      if read -r cpu_previous < "$CPU_FREQ_DIR/scaling_max_freq" &&
         read -r cpu_max < "$CPU_FREQ_DIR/cpuinfo_max_freq" &&
         printf '%s\n' "$cpu_max" | sudo tee "$CPU_FREQ_DIR/scaling_max_freq" >/dev/null 2>&1; then
        CPUMAX_ANTES="$cpu_previous"
      fi
      ;;
    firmware) ;;
    *)
      printf '[nsmbw] NSMBW_CPU_LIMIT inválido (%s), usando firmware\n' "$CPU_LIMIT"
      CPU_LIMIT=firmware
      ;;
  esac
  printf '[nsmbw] RK3326: CPU %s, teto inicial %s kHz, NSMBW_NO_REVERB=%s\n' \
    "$CPU_LIMIT" "$(cat "$CPU_FREQ_DIR/scaling_max_freq" 2>/dev/null)" "$NSMBW_NO_REVERB"
  for zone in /sys/class/thermal/thermal_zone*; do
    if [ -r "$zone/type" ] && read -r zone_type < "$zone/type" && [ "$zone_type" = soc-thermal ]; then
      SOC_TEMP="$zone/temp"
      break
    fi
  done
fi

if [ -n "$ROTATION_SO" ]; then
  LD_PRELOAD="$ROTATION_SO${LD_PRELOAD:+:$LD_PRELOAD}" "$BIN" &
else
  "$BIN" &
fi
PID=$!
echo "[nsmbw] pid $PID"
python3 "$GAMEDIR/tools/exitwatch.py" "$PID" &
WPID=$!

# memória e, no RK3326, temperatura e frequência da CPU a cada 10 s
( while kill -0 $PID 2>/dev/null; do
    echo "[mem] $(awk '/MemAvailable/{a=$2} /SwapFree/{s=$2} END{print "livre " int(a/1024) " MB, swap livre " int(s/1024) " MB"}' /proc/meminfo) rss $(awk '/VmRSS/{print int($2/1024) " MB"}' /proc/$PID/status 2>/dev/null)"
    if [ -n "$SOC_TEMP" ] && read -r soc_mc < "$SOC_TEMP" &&
       read -r cpu_khz < "$CPU_FREQ_DIR/scaling_cur_freq" &&
       read -r cap_khz < "$CPU_FREQ_DIR/scaling_max_freq"; then
      printf '[thermal] soc_mC=%s cpu_kHz=%s cap_kHz=%s\n' "$soc_mc" "$cpu_khz" "$cap_khz"
    fi
    sleep 10
  done ) &

wait $PID
echo "[nsmbw] saiu com $?"
kill $WPID 2>/dev/null
command -v perfnorm >/dev/null && sudo perfnorm 2>/dev/null
[ -n "$CPUMAX_ANTES" ] && echo "$CPUMAX_ANTES" | sudo tee "$CPU_FREQ_DIR/scaling_max_freq" >/dev/null 2>&1
sync
