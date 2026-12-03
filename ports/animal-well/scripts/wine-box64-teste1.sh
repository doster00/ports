#!/bin/bash
# Animal Well, teste 1: Wine x86-64 (Kron4ek 11.22 amd64-wow64) sob box64 v0.4.4 no RG43H, SEM tela.
# Driver gráfico "null" do Wine: janelas existem mas não aparecem; serve para ver o d3d12/vkd3d do Wine criar o
# dispositivo. A troca de imagem (swapchain) deve falhar aqui: é esperado.
# Tudo fica em /home/ark/aw (rootfs, não o exFAT). Não para o ES. Reverter: rm -rf /home/ark/aw
# uso: [WINEDIR=wine9 WINEBIN=wine64] bash wine-box64-teste1.sh [segundos_do_jogo]
A=/home/ark/aw
T=${1:-120}
cd "$A" || exit 1
LOG="$A/teste1.log"
exec > >(tee "$LOG") 2>&1
echo "[t1] $(date) inicio; box64 $(./box64 --version 2>&1 | head -1); wine ${WINEDIR:-wine}/$WB"
export BOX64_LOG=1 BOX64_NOBANNER=0
# libgcc_s/libstdc++/libunwind x86-64 que o box64 traz em x64lib/ (o make install as poria em /usr/lib/box64-*)
export BOX64_LD_LIBRARY_PATH="$A/x64lib"
export GLIBC_TUNABLES=glibc.rtld.execstack=2
WD="$A/${WINEDIR:-wine}"; WB="${WINEBIN:-wine}"
export WINEPREFIX="$A/pfx-${WINEDIR:-wine}" WINEARCH=win64
export WINEDLLOVERRIDES="mscoree=d;mshtml=d;winemenubuilder.exe=d"
W="$A/box64 $WD/bin/$WB"

t0=$(date +%s)
if [ ! -f "$WINEPREFIX/system.reg" ]; then
  echo "[t1] wineboot -i (primeira vez)"
  WINEDEBUG=err+all timeout 900 $W wineboot -i; echo "[t1] wineboot rc=$? em $(( $(date +%s) - t0 )) s"
  WINEDEBUG=-all timeout 300 $W reg add 'HKCU\Software\Wine\Drivers' /v Graphics /d null /f; echo "[t1] reg rc=$?"
  timeout 120 "$A/box64" "$WD/bin/wineserver" -w
fi
t1=$(date +%s)
WINEDEBUG=-all timeout 300 $W cmd /c ver; echo "[t1] cmd /c ver rc=$? em $(( $(date +%s) - t1 )) s"

echo "[t1] jogo por $T s"
cd "$A/game"
t2=$(date +%s)
# renderer=vulkan: com o driver null não há contexto GL, e a fábrica DXGI do wined3d (GL) falhava (hr 0x887a0004)
WINE_D3D_CONFIG="${WINE_D3D_CONFIG:-renderer=vulkan}" \
WINEDEBUG="err+all,+d3d12,+dxgi,warn+vulkan,warn+seh" VKD3D_DEBUG=warn timeout "$T" $W "Animal Well.exe" &
P=$!
( for i in $(seq 1 $((T/10))); do sleep 10; kill -0 $P 2>/dev/null || break
    echo "[cpu] $(top -b -n1 | awk 'NR>7 && $9>1 {printf "%s:%s%% ", $12, $9}' | head -c 300) | livre $(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo) MB"
  done ) &
wait $P; echo "[t1] jogo saiu rc=$? em $(( $(date +%s) - t2 )) s"
timeout 60 "$A/box64" "$WD/bin/wineserver" -k 2>/dev/null
pkill -f "$WD/" 2>/dev/null
echo "[t1] $(date) fim"
