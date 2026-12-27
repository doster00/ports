#!/bin/bash
# PORTMASTER: psychonauts.zip, Psychonauts.sh
# Psychonauts (2005) — recompilação estática do Psychonauts.exe (Psychonauts-nx, Ligux01, MIT) com a
# plataforma Linux handheld (runtime/linux: SDL2 KMSDRM + OpenGL ES 3.2). Port: doster00.
# RASCUNHO (fase 4, 21/12/2026): nunca rodou num aparelho. O pacote não traz nada do jogo: copie o
# conteúdo da pasta do jogo (Steam/GOG, sem alteração) para ports/psychonauts/gamedata/.

# ---- O EmulationStation fecha durante o jogo (no R36S libera ~100-230 MB) e volta ao sair, mesmo se o jogo
# cair (port-knowledge/entries/launcher-closes-es.md). Arquivo vazio ports/psychonauts/keepes mantém o ES aberto.
PSY_SELF=$(readlink -f "$0")
if [ -z "${PSY_DETACHED:-}" ] && [ ! -f "$(dirname "$PSY_SELF")/psychonauts/keepes" ] \
   && systemctl is-active --quiet emulationstation 2>/dev/null \
   && command -v systemd-run >/dev/null && sudo -n true 2>/dev/null; then
  exec sudo -n systemd-run --unit="psychonauts-port" --collect --wait --quiet \
    --uid="$(id -un)" --gid="$(id -gn)" -p "ExecStopPost=+/bin/systemctl start emulationstation" \
    -E PSY_DETACHED=1 -E HOME="$HOME" -E TERM="${TERM:-linux}" -E LANG="${LANG:-C.UTF-8}" \
    /bin/bash "$PSY_SELF"
fi
if [ "${PSY_DETACHED:-}" = 1 ] && systemctl is-active --quiet emulationstation 2>/dev/null; then
  sudo -n systemctl stop emulationstation && echo "EmulationStation parado (volta ao sair)" > /tmp/psychonauts-es.txt
fi

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi
source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

# A pasta do port a partir do próprio script (/roms, /roms2, /mnt/mmc...), nunca fixa.
GAMEDIR="$(dirname "$PSY_SELF")/psychonauts"
cd "$GAMEDIR" || exit 1
mkdir -p "$GAMEDIR/logs" "$GAMEDIR/conf"
# Até 3 logs do lançador; os do programa (logs/psychonauts.log...) são reescritos a cada execução,
# o anterior guardado como .prev.
for n in 2 1; do [ -f "$GAMEDIR/logs/launcher.$n.log" ] && mv -f "$GAMEDIR/logs/launcher.$n.log" "$GAMEDIR/logs/launcher.$((n+1)).log"; done
[ -f "$GAMEDIR/logs/launcher.log" ] && mv -f "$GAMEDIR/logs/launcher.log" "$GAMEDIR/logs/launcher.1.log"
for f in psychonauts.log psychonauts-stdout.log stage.txt early.txt; do
  [ -f "$GAMEDIR/logs/$f" ] && mv -f "$GAMEDIR/logs/$f" "$GAMEDIR/logs/$f.prev"
done
exec > >(tee "$GAMEDIR/logs/launcher.log") 2>&1
echo "Psychonauts: $CFW_NAME em $DEVICE_NAME ($DEVICE_ARCH), ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}, RAM $(awk '/MemTotal/{print int($2/1024)" MB"}' /proc/meminfo), $(date)"

BIN="${PSY_BIN:-$GAMEDIR/psychonauts.aarch64}"   # PSY_BIN: outro binário (testes)
LDSO=/lib/ld-linux-aarch64.so.1

if [ "$DEVICE_ARCH" != "aarch64" ] || [ ! -e "$LDSO" ]; then
  pm_message "Psychonauts precisa de um sistema aarch64 (64 bits). Este é $DEVICE_ARCH."
  sleep 6; pm_finish; exit 1
fi
if ! ls "$GAMEDIR/gamedata/" 2>/dev/null | grep -qi '^psychonauts\.exe$'; then
  pm_message "Copie o conteúdo da pasta do Psychonauts (Steam ou GOG, sem alteração: Psychonauts.exe, WorkResource, *.ppf...) para ports/psychonauts/gamedata/ e abra de novo."
  sleep 8; pm_finish; exit 1
fi

# Slots de perfil: o jogo grava em Profiles/Profile N/ mas nunca cria essas pastas (uma instalação de PC
# que já jogou, ou a Steam Cloud, as tem; uma instalação nova não). Cria só as que faltam, vazias, na
# grafia que já existir (a busca do programa ignora caixa; duas grafias seriam ambíguas).
prof=$(find "$GAMEDIR/gamedata" -maxdepth 1 -type d -iname profiles 2>/dev/null | head -n 1)
[ -n "$prof" ] || prof="$GAMEDIR/gamedata/Profiles"
for n in 1 2 3; do
  find "$prof" -maxdepth 1 -type d -iname "profile $n" 2>/dev/null | grep -q . || mkdir -p "$prof/Profile $n"
done

# exFAT não guarda o bit de execução: tenta o chmod e, se o arquivo continuar sem ele, roda pelo
# carregador dinâmico (o programa acha a pasta do port por PSYNX_PORT_DIR, não por /proc/self/exe).
chmod +x "$BIN" 2>/dev/null
if [ -x "$BIN" ]; then RUN=("$BIN"); else RUN=("$LDSO" "$BIN"); echo "sem bit de execução (exFAT): rodando por $LDSO"; fi

# Bibliotecas que faltem no sistema (FFmpeg 61, OpenAL, Vorbis): o programa procura em libs/ ao lado
# (rpath $ORIGIN/libs). Nada é trocado no sistema; a falta é dita antes de abrir.
missing=$("$LDSO" --list "$BIN" 2>&1 | awk '/not found/{print $1}' | tr '\n' ' ')
if [ -n "$missing" ]; then
  echo "bibliotecas ausentes: $missing"
  pm_message "Faltam bibliotecas no sistema: $missing(veja ports/psychonauts/README-LEIAME.txt)"
  sleep 8; pm_finish; exit 1
fi

# Painel retrato (RG52 Mini 720x1280): o present ainda não gira; o programa recusa com mensagem no log
# (PSYNX_ROTATE=0 aceita a imagem deitada). RG52 NÃO TESTADO.
if [ "${DISPLAY_HEIGHT:-0}" -gt "${DISPLAY_WIDTH:-0}" ] 2>/dev/null; then
  echo "painel retrato ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}: imagem girada 270° pelo programa (PSYNX_ROTATE=90 em conf/port.env inverte)"
fi

# ---- Governadores de CPU/GPU/DDR em performance durante o jogo; os valores exatos de antes voltam no
# trap EXIT (também se o jogo cair). PSY_CLOCKS=0 em conf/port.env ou no ambiente desliga.
[ -f "$GAMEDIR/conf/port.env" ] && source "$GAMEDIR/conf/port.env"
saved_govs=()
govs_set() {
  local f
  for f in /sys/devices/system/cpu/cpufreq/policy*/scaling_governor /sys/class/devfreq/*gpu*/governor /sys/class/devfreq/dmc/governor; do
    [ -w "$f" ] || $ESUDO test -w "$f" 2>/dev/null || continue
    saved_govs+=("$f=$(cat "$f")")
    echo performance | $ESUDO tee "$f" >/dev/null && echo "$f: performance (era ${saved_govs[-1]#*=})"
  done
}
govs_restore() {
  local e
  for e in "${saved_govs[@]}"; do echo "${e#*=}" | $ESUDO tee "${e%%=*}" >/dev/null && echo "${e%%=*}: ${e#*=} de volta"; done
  saved_govs=()
}
trap 'govs_restore; pm_message_end' EXIT   # funcs.txt usa pm_message_end como trap EXIT: este o inclui
trap 'exit 143' TERM INT HUP
[ "${PSY_CLOCKS:-1}" = 1 ] && govs_set
# Tetos opcionais (conf/port.env): PSY_CPU_MAX=1200000 (kHz), PSY_GPU_MAX=400000000 (Hz). Voltam no trap EXIT.
# No R36S o power_allocator divide ~750 mW entre CPU e GPU: GPU mais baixa deixa a CPU mais alta.
cap_set() {
  local f v=$2
  for f in $1; do
    [ -e "$f" ] || continue
    saved_govs+=("$f=$(cat "$f")")
    echo "$v" | $ESUDO tee "$f" >/dev/null && echo "$f: $v (era ${saved_govs[-1]#*=})"
  done
}
[ -n "${PSY_CPU_MAX:-}" ] && cap_set "/sys/devices/system/cpu/cpufreq/policy*/scaling_max_freq" "$PSY_CPU_MAX"
[ -n "${PSY_GPU_MAX:-}" ] && cap_set "/sys/class/devfreq/*gpu*/max_freq" "$PSY_GPU_MAX"

# Controles: o programa lê o pad pelo SDL_GameController (Select+Start por 1 s sai do jogo, salvando o
# que o jogo salvou; arquivos de save são trocados só depois de gravados por inteiro).
export SDL_GAMECONTROLLERCONFIG="${SDL_GAMECONTROLLERCONFIG:-$sdl_controllerconfig}"
export PSYNX_PORT_DIR="$GAMEDIR"
# Resolução interna: o jogo sempre desenha para 640x480; conf/internal-res com "LxA" (ex.: 480x360) desenha
# menor e o present amplia (alivia a GPU). Sem o arquivo, ou com 640x480, é a nativa. A variável
# PSYNX_INTERNAL_RES no ambiente ou em conf/port.env tem preferência.
if [ -z "${PSYNX_INTERNAL_RES:-}" ] && [ -s "$GAMEDIR/conf/internal-res" ]; then
  PSYNX_INTERNAL_RES="$(tr -d ' \r\n' < "$GAMEDIR/conf/internal-res")"
fi
[ -n "${PSYNX_INTERNAL_RES:-}" ] && export PSYNX_INTERNAL_RES && echo "resolução interna: $PSYNX_INTERNAL_RES"
# Distância de visão: teto do plano distante da câmera (o jogo percorre e desenha tudo até ele; no camp aberto
# padrão 6000 = -26% por quadro, fundo vira silhueta; 4000 = 2x mais rápido sem o fundo; nível pede 100010). conf/view-distance com um
# número; 0 desliga (distância original de cada nível). PSYNX_FARZ_MAX no ambiente ou em conf/port.env tem preferência.
if [ -z "${PSYNX_FARZ_MAX:-}" ]; then
  if [ -s "$GAMEDIR/conf/view-distance" ]; then PSYNX_FARZ_MAX="$(tr -cd '0-9' < "$GAMEDIR/conf/view-distance")"; fi
  PSYNX_FARZ_MAX="${PSYNX_FARZ_MAX:-6000}"
fi
export PSYNX_FARZ_MAX && echo "distância de visão: $PSYNX_FARZ_MAX (0 = original)"
# Coisas pequenas na tela: peças do cenário, e personagens/objetos inteiros, que ocupam menos de N pixels (de 360 linhas)
# não são desenhadas; medido no camp do R36S: 24 = -15% por quadro. conf/small-parts com um número; 0 desliga.
# PSYNX_SMALL_CULL (cenário) e PSYNX_SMALL_ENTITY (personagens) no ambiente ou em conf/port.env têm preferência.
SMALL=24
[ -s "$GAMEDIR/conf/small-parts" ] && SMALL="$(tr -cd '0-9' < "$GAMEDIR/conf/small-parts")"
PSYNX_SMALL_CULL="${PSYNX_SMALL_CULL:-${SMALL:-24}}"; PSYNX_SMALL_ENTITY="${PSYNX_SMALL_ENTITY:-${SMALL:-24}}"
export PSYNX_SMALL_CULL PSYNX_SMALL_ENTITY; echo "coisas pequenas: menores que $PSYNX_SMALL_CULL px (cenário) e $PSYNX_SMALL_ENTITY px (personagens) não desenhadas (0 = todas)"
# Ritmo da imagem: conf/pacing com "vblank" segura cada imagem um número inteiro de atualizações da tela (pelo
# contador do DRM; no camp aberto 72% das imagens a 6 = 10 fps regulares, contra 5/6 misturados e ~6% mais rápido
# no padrão "adaptive"). Outros valores: adaptive, vsync. PSYNX_PACING no ambiente ou em conf/port.env tem preferência.
if [ -z "${PSYNX_PACING:-}" ] && [ -s "$GAMEDIR/conf/pacing" ]; then
  PSYNX_PACING="$(tr -cd 'a-z' < "$GAMEDIR/conf/pacing")"
fi
[ -n "${PSYNX_PACING:-}" ] && export PSYNX_PACING && echo "ritmo: $PSYNX_PACING"
# Tela: 4:3 centrado com barras pretas; PSYNX_STRETCH=1 estica; PSYNX_ROTATE=0|90|180|270 força a rotação
# (painel retrato, como o do RG52 Mini, gira 270° sozinho). Ambos em conf/port.env.
for v in PSYNX_STRETCH PSYNX_ROTATE; do [ -n "${!v:-}" ] && export "$v"; done
# Volume: não é mexido aqui.

pm_platform_helper "$BIN"
"${RUN[@]}" "$GAMEDIR/gamedata" </dev/null &
game=$!
# Um SIGTERM do sistema chega ao jogo como pedido de saída limpa (próximo quadro); um segundo encerra.
trap 'kill -TERM $game 2>/dev/null; wait $game; exit 143' TERM INT HUP
wait $game
status=$?
echo "jogo saiu ($status)"
case $status in
  0) ;;
  3) pm_message "Psychonauts.exe não encontrado em ports/psychonauts/gamedata." ; sleep 5 ;;
  *) echo "últimas linhas de logs/psychonauts.log:"; tail -n 15 "$GAMEDIR/logs/psychonauts.log" 2>/dev/null ;;
esac
govs_restore
pm_finish
