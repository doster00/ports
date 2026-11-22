#!/bin/bash
# Testa variaveis do loader e mede se o jogo progride (RSS e linhas de FPS). Rode no console, em CupheadDelta/.
cd /roms/ports/CupheadDelta || exit 1
sudo -n systemctl stop emulationstation.service; sleep 1
run() {
  name=$1; shift
  ( env "$@" SC_FPS=1 SMQ_VERBOSE=0 timeout 28 bash ./launch.sh >/dev/null 2>&1 )
  sleep 2
  rss=$(tail -1 reports/memory-live.log | sed 's/.*rss=\([0-9]*\).*/\1/')
  maxrss=$(awk -F'rss=' '{split($2,a," "); if (a[1]+0>m) m=a[1]+0} END{print m}' reports/memory-live.log)
  fps=$(grep -ciE "fps" launch.log)
  wd=$(grep -c "watchdog" launch.log)
  echo "$name: maxrss=${maxrss}kB fpslines=$fps watchdog=$wd erro=$(grep -cE 'CRASH|SIGSEGV' launch.log)"
  rm -f reports/memory-live.log
}
run base X=1
run raw_egl SC_RAW_EGL_CONTEXTS=1
run pure_sdl SC_PURE_SDL_CONTEXTS=1
run fbo_finish SC_FBO_FINISH=1
run split_upload SC_BUFFER_SPLIT_UPLOAD=1
run no_stencil SC_NO_FORCE_STENCIL=1
run no_opaque SC_NO_OPAQUE_BACKBUFFER=1
sudo -n systemctl start emulationstation.service
