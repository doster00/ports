#!/bin/bash
# Burnout 3: Takedown (Takedawn 0.3.1, recompilacao estatica, build ARM64 de teste)
# Dados do jogo: takedawn/data/Game/Burnout 3 Takedown (do disco do proprio jogador)
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$PATH
DIR="$(cd "$(dirname "$0")" && pwd)/takedawn"
cd "$DIR" || exit 1
chmod +x ./burnout3 2>/dev/null    # cartao exFAT perde o +x

LOG="$DIR/log.txt"
{
  echo "[bo3] $(date) $(tr -d '\0' < /proc/device-tree/model 2>/dev/null)"
  echo "[bo3] $(uname -r) $(ldd --version | head -1)"
  grep -E "MemTotal|MemAvailable" /proc/meminfo
  for c in /sys/class/drm/card*-DSI-*/; do echo "[bo3] painel $c $(head -1 "$c/modes" 2>/dev/null)"; done
} > "$LOG"

# CPU, GPU e memoria no maximo enquanto o jogo roda
OLD=""
for f in /sys/devices/system/cpu/cpufreq/policy*/scaling_governor $(ls -d /sys/class/devfreq/*gpu* /sys/class/devfreq/dmc 2>/dev/null | sed 's|$|/governor|'); do
  [ -f "$f" ] || continue
  OLD="$OLD $f=$(cat "$f")"
  echo performance | sudo -n tee "$f" > /dev/null
done
restore() {
  for p in $OLD; do echo "${p#*=}" | sudo -n tee "${p%%=*}" > /dev/null; done
  [ -n "$GPID" ] && kill "$GPID" 2>/dev/null
}
trap restore EXIT

export SDL_GAMECONTROLLERCONFIG_FILE="/opt/inttools/gamecontrollerdb.txt"
export SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0
export RECOMP_KEYBOARD=0
[ -f /usr/share/vulkan/icd.d/mali_icd.json ] && export VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/mali_icd.json

# Tela cheia: a janela 1280x960 nao cabia e virava 960x720 deslocada
export RECOMP_PRESENT_FULLSCREEN=1
# Menu do Takedawn em Select+L1 (patch nosso no overlay); Select+Start fica so para sair
export RECOMP_OVERLAY_PAIR=leftshoulder
# Teste 5: fast_kick volta ao padrao (o Sleep(1) atrasava cada resposta ao jogo; sobram nucleos)
# Teste 7 (analise do tradutor): perfilador embutido, 1 linha CSV por quadro + divisao do executor
# (desligado; para medir de novo descomente as duas linhas)
# export RECOMP_TRACE="pb_split=$DIR/pbsplit.csv:4,pacing"
# export RECOMP_FLIP_LOG=1

# Um nucleo para cada thread pesada (como o Takedawn faz no Android, android_perf.c):
# guest-main (jogo) -> cpu1, nv2a-ack (tradutor de video) -> cpu2, mcpx-apu (som) -> cpu3, resto -> cpu0
pin_threads() {
  local pid=$1
  while kill -0 "$pid" 2>/dev/null; do
    for t in /proc/$pid/task/*; do
      case "$(cat "$t/comm" 2>/dev/null)" in
        guest-main) c=1 ;; nv2a-ack) c=2 ;; mcpx-apu) c=3 ;; *) c=0 ;;
      esac
      taskset -pc $c "${t##*/}" > /dev/null 2>&1
    done
    sleep 5
  done
}
# Teste 4: aliviar a CPU/GPU do A53/Mali-G52
export RECOMP_GAME_RACE_CLOCK=1        # "Potato mode": corrida no tempo real (varios passos por quadro), sem camera lenta
export BO3_RACE_30FPS=0                # Teste 6 (patch nosso): corrida sempre no modo 30 Hz do jogo, relogio real; 0 = como antes
export RECOMP_GFX_FILM_UPSCALE=off    # videos sem o aumento FSRCNNX (padrao "best")
export RECOMP_GFX_BLOOM=0              # pula as passadas de brilho
export RECOMP_GFX_MOTION_BLUR=0        # pula o borrao de movimento
# RECOMP_AC97_READY=0 (sem chip de som) faz o jogo cair na inicializacao (SIGSEGV em 0xFFFFFFEC): nao usar
# Sair com Select+Start: o gptokeyb fecha por killall <nome>, e o jogo renomeia a
# thread principal para "sdl-main" (o nome "burnout3" nunca casa).
if [ -x /opt/inttools/gptokeyb ]; then
  LD_PRELOAD= /opt/inttools/gptokeyb -1 "sdl-main" > /dev/null 2>&1 &
  GPID=$!
fi

# 1a vez: confere os arquivos do disco no lugar (nada e copiado, ~30 s)
GAME="$DIR/data/Game"
if [ ! -f "$GAME/.complete" ] && [ -f "$GAME/Burnout 3 Takedown/default.xbe" ]; then
  ./burnout3 --install "$GAME/Burnout 3 Takedown" --dest "$GAME" 2>&1 | grep -v '^PROGRESS' >> "$LOG"
fi

./burnout3 "$@" >> "$LOG" 2>&1 &
GAME=$!
command -v taskset > /dev/null && { sleep 3; pin_threads $GAME & }
wait $GAME
echo "[bo3] saiu rc=$?" >> "$LOG"
