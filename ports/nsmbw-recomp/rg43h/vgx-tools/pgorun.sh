#!/bin/bash
# pgorun.sh SEGUNDOS : roda o NSMBW instrumentado (PGO) com o ES parado; grava o perfil ao fim
# (SIGUSR1 -> pgodump.so) em /roms/ports/nsmbw/pgo/*.profraw. Log em /tmp/pgorun.log.
# Para encerrar antes: touch /tmp/pgo.stop
T=${1:-600}
G=/roms/ports/nsmbw
B=$G/WiiCompiled.pgogen
rm -f /tmp/pgo.stop
sudo systemctl stop emulationstation; sleep 1
cd $G
export LD_LIBRARY_PATH=$G/libs-vgx
export WIICOMPILED_DATA_DIR=$G/data NSMBW_NO_UPDATE_CHECK=1 NSMBW_NO_DVD_PRELOAD=1 NSMBW_PROMPTS=pad NSMBW_LOG_FPS=1
export SDL_VIDEO_DRIVER=kmsdrm SDL_AUDIO_DRIVER=alsa NSMBW_NO_REVERB=1 NSMBW_NO_MENU_PATCH=1
for ctl in /opt/system/Tools/PortMaster/control.txt /roms/ports/PortMaster/control.txt; do
  [ -f "$ctl" ] && { source "$ctl" >/dev/null 2>&1; get_controls >/dev/null 2>&1; break; }
done
export LLVM_PROFILE_FILE=$G/pgo/nsmbw-%p.profraw
export PGODUMP_ADDR=$(cat $G/pgo/addr.txt)
chmod +x $B
sudo perfmax performance >/dev/null 2>&1
echo "[pgorun] $(date) inicio T=$T" > /tmp/pgorun.log
LD_PRELOAD=$G/pgo/pgodump.so $B >> /tmp/pgorun.log 2>&1 &
pid=$!
for i in $(seq 1 $T); do
  sleep 1
  kill -0 $pid 2>/dev/null || break
  [ -f /tmp/pgo.stop ] && break
done
echo "[pgorun] gravando perfil" >> /tmp/pgorun.log
kill -USR1 $pid 2>/dev/null
for i in $(seq 1 120); do
  sleep 1
  grep -q "__llvm_profile_write_file ->" /tmp/pgorun.log && break
done
kill -9 $pid 2>/dev/null
echo "[pgorun] fim" >> /tmp/pgorun.log
sudo perfnorm >/dev/null 2>&1
sudo systemctl start emulationstation
for i in 1 2 3; do sleep 3; amixer -q sset Master 0% 2>/dev/null || amixer -q sset Playback 0%; done
