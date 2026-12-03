#!/bin/bash
# Animal Well (Switch) — roda o dmhost com imagem no painel (Vulkan, VK_KHR_display), som ALSA e o controle embutido.
D=$(cd "$(dirname "$0")" && pwd); LOG="$D/log.txt"
exec >"$LOG" 2>&1
echo "[animalwell] $(date) início"
DATA="$HOME/.local/share/animalwell-switch"; [ "$(id -u)" = 0 ] && DATA=/home/ark/.local/share/animalwell-switch
mkdir -p "$DATA/save" "$DATA/cache"
stopped=0
restore() {
  [ $stopped = 1 ] && sudo -n systemctl start emulationstation.service
  echo "[animalwell] $(date) fim"
}
trap restore EXIT
trap 'exit 143' TERM INT
for need in dmhost patched/main.patched.bin patched/sdk.patched.bin spv; do
  [ -e "$D/$need" ] || { echo "[animalwell] falta $D/$need: gere os arquivos do jogo no PC (ver LEIA-ME.txt)"; exit 2; }
done
# a tela (VK_KHR_display) só fica livre com o ES parado
if systemctl is-active --quiet emulationstation.service; then sudo -n systemctl stop emulationstation.service && stopped=1; sleep 1; fi
export DM_AUDIO=1                       # som pelo ALSA (sem isso o host usa uma saída muda)
export DM_VK_POOL=0                     # obrigatório no Mali-G52 g29p1: com nullDescriptor o compilador do driver cai em shaders com textureSize
export DM_SAVE="$DATA/save" DM_PIPELINE_CACHE="$DATA/cache/pipeline.cache" DM_SPV_DIR="$D/spv"
[ -f "$D/port.env" ] && . "$D/port.env"  # ajustes do usuário (ex.: DM_FRONT_FILTER=linear, DM_ALSA_LATENCY_MS=60)
cd "$D" && ./dmhost patched
echo "[animalwell] dmhost saiu com $?"
