#!/bin/bash
set -u
PORT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 1
cd -- "$PORT_DIR" || exit 1
if [ "${SMQ_DISPLAY_LOCK_HELD:-0}" != 1 ]; then exec 9>/tmp/ports-android-display-$(id -u).lock; flock -n 9 || exit 3; fi
exec >launch.log 2>&1
date -Is
REPORT=${SMQ_REPORT:-$PWD/reports}
mkdir -p "$REPORT" reports home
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

# Primeira execucao (ou APK novo na pasta): extrai lib/ e assets/ do APK do usuario, mostrando o progresso na tela
TTY=/dev/tty1
sudo -n chmod 666 "$TTY" 2>/dev/null || true
[ -w "$TTY" ] || TTY=/dev/null
if ! python3 ./setup.py --check; then
 printf '\033c\n  Children of Morta - preparando o jogo a partir do APK\n\n' >"$TTY"
 python3 -u ./setup.py 2>&1 | tee "$TTY"
 ok=${PIPESTATUS[0]}
 if [ "$ok" != 0 ]; then
  printf '\n  Nao foi possivel preparar o jogo (detalhes em childrenofmorta/setup.log).\n  Voltando ao menu em 15 s...\n' >"$TTY"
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
# Children of Morta: bibliotecas nativas que o jogo carrega por P/Invoke (EOS e Burst) viram modulos do loader; e o StringView.Init
# (inicializacao dos alocadores de string do jogo) e chamado cedo, antes dos managers que ja usam strings no Awake
export SMQ_LOAD_LIBS="${SMQ_LOAD_LIBS-lib_burst_generated.so,libEOSSDK.so}" SMQ_CALL_STATIC="${SMQ_CALL_STATIC-Altar.DataType.StringView::Init}"
# variaveis ST_* (loader unity6-gles3) e SC_* (smq-loader) ficam as duas exportadas; cada loader le as suas
export ST_SCREEN_W=${RES%x*} ST_SCREEN_H=${RES#*x} ST_FRAMES=1000000 ST_STARTUP_TIMEOUT=180 ST_WATCHDOG=120
export ST_LOGCAT=1 ST_JNILOG=${ST_JNILOG:-0} ST_API_LEVEL=28 ST_FPS=${ST_FPS:-30} ST_FRAME_US=${ST_FRAME_US:-33333}
export ST_NATIVE_CONTROLS=1 ST_CURSOR=0 ST_CLICK_A=0 ST_SWIPE_MOVE=0 ST_GPVIRT=1 ST_PLAY_GAMES_OFFLINE=1
# 60 FPS (teste): crie um arquivo vazio chamado fps60 nesta pasta; apague-o para voltar a 30
if [ -f "$PORT_DIR/fps60" ]; then export ST_FPS=60 ST_FRAME_US=16666 SC_FPS=60 SMQ_TARGET_FPS=60; echo "[com] modo 60 FPS (arquivo fps60)"; fi
if [ ! -f "$PORT_DIR/cutscenes" ]; then export SMQ_NO_VIDEO_PLAY=1; fi
if [ -f "$PORT_DIR/pro" ]; then export SMQ_PAD_NAME="Pro Controller" SMQ_PAD_VID=057e SMQ_PAD_PID=2009; echo "[com] controle: Pro Controller (arquivo pro)"; fi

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
