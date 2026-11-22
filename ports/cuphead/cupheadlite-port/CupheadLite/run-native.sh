#!/bin/bash
# Servidor local + cog (WPE WebKit) direto em DRM/KMS, sem X/Wayland. Usa o Mali e a libc do sistema.
set -eu
cd -- "$(dirname -- "$0")"
unset LD_PRELOAD LD_LIBRARY_PATH
# libs que o firmware removeu (libGL/libGLX/libGLdispatch/libwayland-egl reais), extraidas em syslibs/ sem tocar no sistema
[ -d "$PWD/syslibs" ] && export LD_LIBRARY_PATH="$PWD/syslibs"
SOC=$(tr '\0' ' ' </proc/device-tree/compatible 2>/dev/null || true)
echo "[chl] SoC: ${SOC:-desconhecido}  res logica: ${CHL_RES:-1280x720}"
PORT=${CHL_PORT:-8765}
python3 ./serve.py "$PWD/game/www" "$PORT" &
for i in $(seq 1 25); do (exec 3<>/dev/tcp/127.0.0.1/$PORT) 2>/dev/null && break; sleep .2; done

# Rotacao: painel vertical (altura > largura) => gira 90 graus. CHL_ROTATION=0..3 forca (padrao auto).
ROT=${CHL_ROTATION:-auto}
if [ "$ROT" = auto ]; then
 ROT=0; sz=$(tr ',' ' ' </sys/class/graphics/fb0/virtual_size 2>/dev/null || true); set -- $sz
 if [ "${1:-0}" -gt 0 ] 2>/dev/null && [ "${2:-0}" -gt "${1:-0}" ] 2>/dev/null; then ROT=1; fi
fi
echo "[chl] rotacao: $ROT"
export XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}
export DBUS_SESSION_BUS_ADDRESS=${DBUS_SESSION_BUS_ADDRESS:-unix:path=$XDG_RUNTIME_DIR/bus}
# Qt6 WebEngine em eglfs/KMS (Mali GBM). Rotacao do painel vertical: QT_QPA_EGLFS_ROTATION (graus).
export QT_QPA_EGLFS_ROTATION=$((ROT * 90 % 360))
# marcador 'chl-game' na linha de comando e usado pelo recover.sh
exec python3 ./player.py "http://127.0.0.1:$PORT/index.html?chl-game"
