#!/bin/bash
# Animal Well, teste 2: Wine 9.0 x86-64 sob box64 no RG43H com servidor X (Xvfb :1, fora da tela) e winex11.
# Xvfb do Debian trixie extraído em /home/ark/aw/xvfb (libs em xvfb/lib); o binário procura o xkbcomp em /tmp/xkb
# (troca de "/usr/bin" no Xvfb, mesmo tamanho), então o xkbcomp é copiado para lá. Nada no sistema.
# Mede: o vkd3d do Wine cria o dispositivo? CPU e memória com o jogo. Não para o ES. Reverter: rm -rf /home/ark/aw
# uso: bash wine-box64-teste2.sh [segundos_do_jogo]
A=/home/ark/aw
T=${1:-120}
cd "$A" || exit 1
LOG="$A/teste2.log"
exec > >(tee "$LOG") 2>&1
echo "[t2] $(date) inicio"
export BOX64_LOG=1 BOX64_NOBANNER=0 BOX64_LD_LIBRARY_PATH="$A/x64lib"
export GLIBC_TUNABLES=glibc.rtld.execstack=2
WD="$A/wine9"
export WINEPREFIX="$A/pfx-wine9" WINEARCH=win64
export WINEDLLOVERRIDES="mscoree=d;mshtml=d;winemenubuilder.exe=d"
W="$A/box64 $WD/bin/wine64"

# servidor X
mkdir -p /tmp/xkb && cp -f "$A/xvfb/xkbcomp" /tmp/xkb/
if [ ! -S /tmp/.X11-unix/X1 ]; then
  LD_LIBRARY_PATH="$A/xvfb/lib" setsid "$A/xvfb/Xvfb" :1 -screen 0 1024x768x24 -nolisten tcp > "$A/xvfb.log" 2>&1 < /dev/null &
  sleep 3
fi
export DISPLAY=:1
echo "[t2] Xvfb: $(pgrep -a Xvfb)"

# ponte Vulkan (src/vkbridge): anuncia VK_KHR_xlib_surface e cria a superfície por VK_KHR_display. O box64 carrega a
# libvulkan nativa por dlopen, então LD_LIBRARY_PATH põe a ponte na frente da real.
export LD_LIBRARY_PATH="$A/vkbridge${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export VKBRIDGE_REAL=/usr/lib/aarch64-linux-gnu/libvulkan.so.1 VKBRIDGE_LOG=1
# só a instância da swapchain pode levar VK_KHR_display (a 1ª com a extensão fica com a tela); o wined3d não desenha
export VKBRIDGE_SKIP_ENGINES="${VKBRIDGE_SKIP_ENGINES:-Damavand,wined3d}"
# libmali: só vê a tela a instância criada sem outra viva → uma instância real compartilhada (vkdisp3.c)
export VKBRIDGE_DISPLAY="${VKBRIDGE_DISPLAY:-shared}"

# driver gráfico x11 (o teste 1 tinha posto null)
WINEDEBUG=-all timeout 300 $W reg delete 'HKCU\Software\Wine\Drivers' /v Graphics /f; echo "[t2] reg delete Graphics rc=$?"

echo "[t2] jogo por $T s"
cd "$A/game"
t2=$(date +%s)
WINE_D3D_CONFIG="${WINE_D3D_CONFIG:-renderer=vulkan}" \
WINEDEBUG="${WINEDEBUG_JOGO:-err+all,+d3d12,+dxgi,+vulkan,warn+seh,warn+x11drv}" VKD3D_DEBUG=warn timeout "$T" $W "Animal Well.exe" &
P=$!
( for i in $(seq 1 $((T/10))); do sleep 10; kill -0 $P 2>/dev/null || break
    echo "[cpu] $(top -b -n1 | awk 'NR>7 && $9>1 {printf "%s:%s%% ", $12, $9}' | head -c 300) | livre $(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) MB"
  done ) &
wait $P; echo "[t2] jogo saiu rc=$? em $(( $(date +%s) - t2 )) s"
timeout 60 "$A/box64" "$WD/bin/wineserver" -k 2>/dev/null
pkill -f "$WD/" 2>/dev/null
pkill -f "$A/xvfb/Xvfb" 2>/dev/null
echo "[t2] $(date) fim"
