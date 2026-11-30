#!/bin/bash
# vgxrun.sh SEGUNDOS [VAR=valor ...]: roda o NSMBW vgx com o ES parado, log em /tmp/vgxrun.log
T=${1:-60}; shift
G=/roms/ports/nsmbw
BIN=${NSMBW_BIN:-WiiCompiled.vgx}
sudo systemctl stop emulationstation; sleep 1
cd $G
export LD_LIBRARY_PATH=$G/libs-vgx
export WIICOMPILED_DATA_DIR=$G/data NSMBW_NO_UPDATE_CHECK=1 NSMBW_NO_DVD_PRELOAD=1 NSMBW_PROMPTS=pad NSMBW_LOG_FPS=1
export SDL_VIDEO_DRIVER=kmsdrm SDL_AUDIO_DRIVER=alsa
# controles como no launcher do port: mapeamento do PortMaster (control.txt + get_controls)
for ctl in /opt/system/Tools/PortMaster/control.txt /roms/ports/PortMaster/control.txt; do
  [ -f "$ctl" ] && { source "$ctl" >/dev/null 2>&1; get_controls >/dev/null 2>&1; break; }
done
echo "[vgxrun] SDL_GAMECONTROLLERCONFIG_FILE=$SDL_GAMECONTROLLERCONFIG_FILE DEVICE=$DEVICE" >> /tmp/vgxrun.pre
for kv in "$@"; do export "$kv"; done
chmod +x ./$BIN
sudo perfmax performance >/dev/null 2>&1
echo "[vgxrun] $(date) inicio T=$T $*" > /tmp/vgxrun.log
timeout -s INT $T ./$BIN >> /tmp/vgxrun.log 2>&1
rc=$?
echo "[vgxrun] saida $rc" >> /tmp/vgxrun.log
sleep 2; pkill -9 -f "^./$BIN" 2>/dev/null
sudo perfnorm >/dev/null 2>&1
sudo systemctl start emulationstation
sleep 4
amixer -q sset Master 0% 2>/dev/null || amixer -q sset Playback 0%
