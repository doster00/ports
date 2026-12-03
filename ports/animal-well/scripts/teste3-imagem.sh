#!/bin/bash
# Animal Well, teste 3: imagem na tela. Para o ES, roda o teste 2 (Wine 9 + box64 + Xvfb + vkbridge, BOX64_DYNAREC=0)
# por T segundos, captura a tela (kmsgrab) e devolve o ES com volume 30%. Roda inteiro no aparelho (setsid), então uma
# queda do SSH não deixa o ES parado.
# uso: setsid nohup bash teste3-imagem.sh [T] >/dev/null 2>&1 </dev/null &
A=/home/ark/aw
T=${1:-180}
L="$A/teste3.log"
exec > "$L" 2>&1
echo "[t3] $(date) inicio"
if ps -eo args | grep -E "^(\./)?rushrally|/roms/ports/.*\.sh" | grep -v grep; then
  echo "[t3] tem jogo aberto: abortado"; exit 1
fi
ES_ATIVO=$(systemctl is-active emulationstation)
echo "[t3] ES: $ES_ATIVO"
sudo systemctl stop emulationstation; sleep 2
echo "[t3] ES parado: $(systemctl is-active emulationstation)"

rm -f "$A"/shot*.rgb
BOX64_DYNAREC=${BOX64_DYNAREC:-0} WINEDEBUG_JOGO="${WINEDEBUG_JOGO:-err+all,+dxgi,warn+d3d12,warn+vulkan}" bash "$A/teste2.sh" "$T" > /dev/null 2>&1 &
TP=$!
for s in ${CAPS:-60 100 140}; do
  [ "$s" -lt "$T" ] || break
  sleep $(( s - ${prev:-0} )); prev=$s
  sudo timeout 20 ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 \
    -f rawvideo -pix_fmt rgb24 "$A/shot$s.rgb" && echo "[t3] captura $s s: $(stat -c %s "$A/shot$s.rgb") bytes"
done
wait $TP
echo "[t3] teste2 terminou"

if [ "$ES_ATIVO" = active ]; then
  sudo systemctl start emulationstation
  for i in 1 2; do sleep 5
    amixer -q sset Master 30% 2>/dev/null || amixer -q sset Playback 30% 2>/dev/null
  done
fi
command -v perfnorm >/dev/null && sudo perfnorm 2>/dev/null
echo "[t3] ES: $(systemctl is-active emulationstation); volume 30%"
echo "[t3] $(date) fim"
