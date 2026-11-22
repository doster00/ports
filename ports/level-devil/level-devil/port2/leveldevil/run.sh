#!/bin/bash
# Roda como root (chamado pelo atalho). uso: run.sh <weston_pkg_0.2.squashfs>
# Dois caminhos de video, escolhidos pelo driver do aparelho:
#   direto: o Mali tem plataforma Wayland (ex.: RG52 Mini). Weston desenha pela GPU (DRM + GL) e o motor
#           Defold e cliente Wayland. A camada crusty nao e usada.
#   crusty: o Mali so tem GBM (ex.: R36S). westonwrap do PortMaster: Weston sem video + Xwayland, e a camada
#           crusty leva o EGL do motor para a tela.
# LEVELDEVIL_VIDEO=direto|crusty forca um deles.
G="$(cd "$(dirname "$0")" && pwd)"; W=/tmp/weston
mountpoint -q $W || { mkdir -p $W; mount "$1" $W || { echo "[leveldevil] nao montou a runtime weston"; exit 1; }; }

LIBDIR=/usr/lib/aarch64-linux-gnu
EGLLIB=$(readlink -f $LIBDIR/libEGL.so.1 2>/dev/null)
MODE=${LEVELDEVIL_VIDEO:-}
if [ -z "$MODE" ]; then
  if grep -a -q EGL_KHR_platform_wayland "$EGLLIB" 2>/dev/null; then MODE=direto; else MODE=crusty; fi
fi
echo "[leveldevil] EGL do sistema: $EGLLIB; video: $MODE"

cd "$G"
export HOME="$G/home" XDG_DATA_HOME="$G/home/.local/share"; mkdir -p "$XDG_DATA_HOME"
export LDEXT_PRELUDE="$G/prelude.lua"
# o motor nao le o controle direto (senao o analogico esquerdo tambem move o cursor); tudo vem do gptokeyb
export LDEXT_NOJOY=${LDEXT_NOJOY:-1}
# o jogo desenha o proprio cursor (amarelo): o ponteiro do sistema usa um tema transparente
export XCURSOR_PATH="$G/cursors" XCURSOR_THEME=blank XCURSOR_SIZE=24
[ -n "$LD_DEBUGLOG" ] && export LDEXT_LOG=1 LDEXT_GAME_LOG=1 LDEXT_FPS=1

if [ "$MODE" = crusty ]; then
  # libGLESv1_CM.so.1 do sistema pode ser a generica (glvnd), que nao enxerga o contexto do Mali; o motor a
  # carrega antes da GLESv2 e glGetString devolve nulo. Um link em /tmp aponta o nome para a mesma biblioteca.
  mkdir -p /tmp/leveldevil-lib
  ln -sfn "$(readlink -f $LIBDIR/libGLESv2.so.2)" /tmp/leveldevil-lib/libGLESv1_CM.so.1
  env LDEXT_EGLFIX=1 WRAPPED_PRELOAD="$G/lib/ldext.so" WRAPPED_LIBRARY_PATH="/tmp/leveldevil-lib:$G/lib" \
    $W/westonwrap.sh headless noop kiosk crusty_x11egl \
    ./dmengine --config=graphics.opengl_core_profile_hint=0 --config=graphics.opengl_version_hint=30 "$G/game.projectc"
  RC=$?
  $W/westonwrap.sh cleanup >/dev/null 2>&1
  echo "[leveldevil] dmengine saiu com $RC"
  rm -rf /tmp/leveldevil-lib; rm -f /tmp/share /tmp/fonts; umount -l $W 2>/dev/null
  exit $RC
fi

# --- caminho direto ---
pkill -9 -x wp_weston; pkill -9 -x seatd; rm -f /run/seatd.sock
# O Weston (DRM) zera o brilho do painel ao assumir a tela: guarda o valor e repoe depois.
BL=$(ls -d /sys/class/backlight/*/ 2>/dev/null | head -1)brightness
BRIGHT=$(cat "$BL" 2>/dev/null); [ "${BRIGHT:-0}" -gt 0 ] 2>/dev/null || BRIGHT=128

# Painel montado em pe (ex.: RG52 Mini, 720x1280): gira a saida para paisagem.
CONN=""; RES=""
for c in /sys/class/drm/card*-*; do
  [ "$(cat $c/status 2>/dev/null)" = connected ] && { CONN=${c##*/}; CONN=${CONN#card?-}; RES=$(head -1 $c/modes | grep -o '^[0-9]*x[0-9]*'); break; }
done
TR=normal
[ -n "$RES" ] && [ "${RES%x*}" -lt "${RES#*x}" ] && TR=rotate-270
[ -n "$LEVELDEVIL_ROTATE" ] && TR=$LEVELDEVIL_ROTATE
echo "[leveldevil] saida $CONN modo $RES transform $TR brilho $BRIGHT"
printf '[core]\nidle-time=0\n\n[output]\nname=%s\nscale=1\ntransform=%s\n' "$CONN" "$TR" > /tmp/leveldevil-weston.ini

export XDG_RUNTIME_DIR=/tmp/weston_runtime; rm -rf $XDG_RUNTIME_DIR; mkdir -p $XDG_RUNTIME_DIR; chmod 700 $XDG_RUNTIME_DIR
ln -sfn $W/share /tmp/share; ln -sfn $W/fonts /tmp/fonts
export XKB_CONFIG_ROOT=/tmp/share/xkb
L=$W/lib_aarch64/libweston-14; M=$W/lib_aarch64/weston
export WESTON_MODULE_MAP="drm-backend.so=$L/drm-backend.so;gl-renderer.so=$L/gl-renderer.so;kiosk-shell.so=$M/kiosk-shell.so;"
export WESTON_DATA_DIR=$W/data WESTON_LIBEXEC_DIR=$W/libexec
cd $W
LD_LIBRARY_PATH=$W/lib_aarch64 ./seatd > "$G/seatd.log" 2>&1 &
sleep 0.5
LD_LIBRARY_PATH=$W/lib_aarch64 ./wp_weston -c /tmp/leveldevil-weston.ini -B drm --drm-device card0 --renderer=gl --shell=kiosk-shell.so -i0 -Swayland-5 > "$G/weston.log" 2>&1 &
for i in $(seq 60); do [ -e $XDG_RUNTIME_DIR/wayland-5 ] && break; sleep 0.1; done
if [ ! -e $XDG_RUNTIME_DIR/wayland-5 ]; then
  echo "[leveldevil] o Weston nao subiu:"; tail -15 "$G/weston.log"
  pkill -9 -x wp_weston; pkill -9 -x seatd; echo $BRIGHT > "$BL"; exit 1
fi
( for i in 1 2 3 4 5 6; do sleep 0.5; echo $BRIGHT > "$BL"; done ) 2>/dev/null &

cd "$G"
# libwayland-egl do sistema aponta para o Mali e nao tem wl_egl_window_*: usa a da runtime
env -u DISPLAY WAYLAND_DISPLAY=wayland-5 XDG_SESSION_TYPE=wayland LD_LIBRARY_PATH=$W/lib_aarch64/extra_wayland \
    LD_PRELOAD="$G/lib/ldext.so" ./dmengine "$G/game.projectc"
RC=$?
echo "[leveldevil] dmengine saiu com $RC"
pkill -9 -x wp_weston; pkill -9 -x seatd; rm -f /run/seatd.sock
echo $BRIGHT > "$BL" 2>/dev/null
rm -f /tmp/share /tmp/fonts; umount -l $W 2>/dev/null
exit $RC
