#!/bin/bash
set -u
PORT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 1
cd -- "$PORT_DIR" || exit 1
if [ "${SMQ_DISPLAY_LOCK_HELD:-0}" != 1 ]; then exec 9>/tmp/ports-android-display-$(id -u).lock; flock -n 9 || exit 3; fi
exec >launch.log 2>&1
date -Is
REPORT=${SMQ_REPORT:-$PWD/reports}
mkdir -p "$REPORT" reports home
# Pouca memoria (ex.: R36S, ~1 GB): crie um arquivo chamado lowmem nesta pasta; apague (ou renomeie) para desligar.
# Liga texturas de 16 bits no loader (ST_TEXTURE_16BIT) e aumenta o zram da sessao para 640 MB.
# No R36S (05/11) nao mudou a memoria usada (RSS maxima 737 MB com e sem) nem a imagem: nao precisa ligar.
# Se o arquivo tiver um numero (ex.: 8388608), so texturas com pelo menos esse tamanho em bytes sao convertidas
# (ST_TEXTURE_16BIT_MIN_BYTES): atlas pequenos de UI/personagens ficam em 32 bits. Arquivo vazio = tudo converte.
if [ -f "$PORT_DIR/lowmem" ]; then
 export ST_TEXTURE_16BIT=1 SMQ_ZRAM_MB=${SMQ_ZRAM_MB:-640}
 lm=$(tr -dc '0-9' <"$PORT_DIR/lowmem" 2>/dev/null || true)
 [ -n "$lm" ] && export ST_TEXTURE_16BIT_MIN_BYTES=$lm
 echo "[vs] modo pouca memoria (arquivo lowmem, min_bytes=${lm:-padrao})"
fi
# Diagnostico de imagem: crie um arquivo vazio chamado shots nesta pasta. O loader grava reports/shots/shot_*.ppm
# (o quadro que o jogo desenha, 1 a cada ~6 s a 30 fps, ~1 MB cada). Apague o arquivo shots e a pasta reports/shots depois.
if [ -f "$PORT_DIR/shots" ]; then
 mkdir -p "$PORT_DIR/reports/shots"
 export ST_SCREENSHOT=1 ST_SCREENSHOT_EVERY=${ST_SCREENSHOT_EVERY:-180} ST_SHOT_DIR="$PORT_DIR/reports/shots"
 echo "[vs] capturas de tela (arquivo shots)"
fi
bash ./zram-session.sh start "$REPORT" || echo "[smq] zram opcional indisponivel"
game_pid=
memory_watch=
finish(){
 result=$?; trap - EXIT
 if [[ -n $memory_watch ]];then kill "$memory_watch" 2>/dev/null || true;wait "$memory_watch" 2>/dev/null || true;fi
 if [[ -n $game_pid ]] && kill -0 "$game_pid" 2>/dev/null;then
  kill -TERM "$game_pid" 2>/dev/null || true
  for i in {1..10};do kill -0 "$game_pid" 2>/dev/null || break;sleep .2;done
  kill -KILL "$game_pid" 2>/dev/null || true;wait "$game_pid" 2>/dev/null || true
 fi
 bash ./zram-session.sh stop "$REPORT" || true
 if [[ -f $REPORT/gpu-directory ]];then
  gpu=$(cat "$REPORT/gpu-directory")
  if [[ $gpu =~ ^/dev/shm/smq-gpu-[0-9]+$ && -d $gpu ]];then rm -rf "$gpu";fi
 fi
 exit "$result"
}
trap finish EXIT
trap 'exit 143' TERM INT

# Primeira execucao (ou APK novo na pasta): extrai lib/ e assets/ dos APKs do usuario, mostrando o progresso na tela
TTY=/dev/tty1
sudo -n chmod 666 "$TTY" 2>/dev/null || true
[ -w "$TTY" ] || TTY=/dev/null
if ! python3 ./setup.py --check; then
 printf '\033c\n  Vampire Survivors - preparando o jogo a partir dos APKs\n\n' >"$TTY"
 python3 -u ./setup.py 2>&1 | tee "$TTY"
 ok=${PIPESTATUS[0]}
 if [ "$ok" != 0 ]; then
  printf '\n  Nao foi possivel preparar o jogo (detalhes em vampiresurvivors/setup.log).\n  Voltando ao menu em 15 s...\n' >"$TTY"
  sleep 15; printf '\033c' >"$TTY"; exit 7
 fi
 sleep 2; printf '\033c' >"$TTY"
fi
LOADER=$(python3 ./setup.py --loader)
for f in "$LOADER" runtime/ld-linux-aarch64.so.1 lib/libmain.so lib/libunity.so; do
 [ -e "$f" ] || { echo "[smq] faltando $f"; exit 7; }
done
# o adaptador aponta o Unity para o APK preparado (qualquer nome)
apk=$(python3 ./setup.py --apk)
[ -n "$apk" ] && export SMQ_APK="$PORT_DIR/$apk" SMQ_APK_ASSETS_DIR="$PORT_DIR"
echo "[smq] APK: ${SMQ_APK:-?}"

# Resolucao: padrao = tela do aparelho (fb0/drm); R36S = 640x480, RG43V = 1024x768. Forcar: SMQ_RES=800x600
if [ -z "${SMQ_RES:-}" ]; then
 SMQ_RES=$(tr ',' 'x' </sys/class/graphics/fb0/virtual_size 2>/dev/null || true)
 case "$SMQ_RES" in [0-9]*x[0-9]*) ;; *) SMQ_RES=1024x768;; esac
 # painel vertical (ex.: 720x1280): o jogo desenha em paisagem e o SDL do sistema gira
 if [ "${SMQ_RES#*x}" -gt "${SMQ_RES%x*}" ] 2>/dev/null; then SMQ_RES=${SMQ_RES#*x}x${SMQ_RES%x*}; fi
fi
RES=$SMQ_RES
echo "[smq] resolucao: $RES"
# Log detalhado de JNI (para depurar): SMQ_VERBOSE=1
VERB=${SMQ_VERBOSE:-0}
export SDL_GAMECONTROLLERCONFIG_FILE="$PORT_DIR/controls/gamecontrollerdb.txt"
export SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0 MALLOC_ARENA_MAX=2
export SC_SCREEN_W=${RES%x*} SC_SCREEN_H=${RES#*x} SC_FPS=${SC_FPS:-0} SC_FRAMES=0 SC_WATCHDOG=180
export SC_VERBOSE=$VERB SC_LOGCAT=1 SC_JNILOG=$VERB SC_FACE_LAYOUT=${SC_FACE_LAYOUT:-firmware}
export HOME="$PWD/home" XDG_CONFIG_HOME="$PWD/home/.config" XDG_DATA_HOME="$PWD/home/.local/share"
export SMQ_REPORT="$REPORT" SMQ_NO_SEMFIX=1 SMQ_NO_CURSOR=1 SMQ_EXTRA_LIBS=""
# rastreio silencioso do IL2CPP (so serve de relogio para o limite de FPS); SMQ_TRACE=1 liga o rastreio completo (diagnostico)
[ -n "${SMQ_TRACE:-}" ] || export SMQ_ILQUIET=1
# Vampire Survivors: a biblioteca nativa que o jogo carrega por P/Invoke (Burst) vira modulo do loader.
export SMQ_LOAD_LIBS="${SMQ_LOAD_LIBS-lib_burst_generated.so}"
# variaveis ST_* (loader unity6-gles3) e SC_* (smq-loader) ficam as duas exportadas; cada loader le as suas
export ST_SCREEN_W=${RES%x*} ST_SCREEN_H=${RES#*x} ST_FRAMES=1000000 ST_STARTUP_TIMEOUT=180 ST_WATCHDOG=120
export ST_LOGCAT=1 ST_JNILOG=${ST_JNILOG:-0} ST_API_LEVEL=${ST_API_LEVEL:-25} ST_FPS=${ST_FPS:-30} ST_FRAME_US=${ST_FRAME_US:-33333}
export ST_NATIVE_CONTROLS=1 ST_CURSOR=0 ST_CLICK_A=0 ST_SWIPE_MOVE=0 ST_GPVIRT=1 ST_PLAY_GAMES_OFFLINE=1
# 60 FPS (teste): crie um arquivo vazio chamado fps60 nesta pasta; apague-o para voltar a 30
if [ -f "$PORT_DIR/fps60" ]; then export ST_FPS=60 ST_FRAME_US=16666 SC_FPS=60 SMQ_TARGET_FPS=60; echo "[vs] modo 60 FPS (arquivo fps60)"; fi
# Tela 4:3 (R36S): crie um arquivo vazio chamado ui43 nesta pasta. A interface e feita para 1920x1200 e o jogo escala pela
# largura (0,333 em 640x480); com CanvasScaler em Shrink ela escala pela altura (0,4), texto 20% maior. Efeito colateral: na tela
# inicial o botao DLC STORE cobre parte do titulo. Escala 0,5 corta os menus. Precisa do adaptador com SMQ_SET_INST (pasta do R36S).
if [ -f "$PORT_DIR/ui43" ]; then export SMQ_SET_INST="${SMQ_SET_INST:-UnityEngine.UI.CanvasScaler::m_ScreenMatchMode=2:0}"; echo "[vs] interface 4:3 (arquivo ui43)"; fi
if [ ! -f "$PORT_DIR/cutscenes" ]; then export SMQ_NO_VIDEO_PLAY=1; fi
if [ -f "$PORT_DIR/pro" ]; then export SMQ_PAD_NAME="Pro Controller" SMQ_PAD_VID=057e SMQ_PAD_PID=2009; echo "[vs] controle: Pro Controller (arquivo pro)"; fi

bash ./run-native.sh &
game_pid=$!
printf '%s\n' "$game_pid" >"$REPORT/game.pid"
python3 ./memory-watch.py "$game_pid" &
memory_watch=$!
wait "$game_pid"
result=$?
printf '%s\n' "$result" >"$REPORT/exit-code"
game_pid=
kill "$memory_watch" 2>/dev/null || true
wait "$memory_watch" 2>/dev/null || true
exit "$result"
