# Trecho do rg52rot para o launcher NextOS V7 do Wario Land: Shake It!
# Colar logo depois das linhas de comentario do topo do launcher original (antes de NXV7_PORT=...).
# rg52rot: portrait panel (RG52 Mini 720x1280) -> the game draws landscape, the picture is turned (wario-shakeit/rg52rot)
for nxrot_c in /sys/class/drm/card*-DSI-*/modes; do read -r nxrot_m < "$nxrot_c" 2>/dev/null || continue; nxrot_w=${nxrot_m%%x*}; nxrot_h=${nxrot_m#*x}; nxrot_h=${nxrot_h%%[!0-9]*}; if [ "${nxrot_h:-0}" -gt "${nxrot_w:-0}" ] 2>/dev/null && [ -f "${0%/*}/wario-shakeit/rg52rot/rg52rot.so" ]; then export LD_PRELOAD="$(cd "${0%/*}" && pwd)/wario-shakeit/rg52rot/rg52rot.so${LD_PRELOAD:+:$LD_PRELOAD}" RG52ROT_DIR=${RG52ROT_DIR:-270}; fi; break; done
