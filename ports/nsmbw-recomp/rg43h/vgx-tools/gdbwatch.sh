#!/bin/bash
G=/roms/ports/nsmbw
sudo systemctl stop emulationstation; sleep 1
cd $G
export LD_LIBRARY_PATH=$G/libs-vgx WIICOMPILED_DATA_DIR=$G/data NSMBW_NO_UPDATE_CHECK=1 NSMBW_NO_DVD_PRELOAD=1 NSMBW_PROMPTS=pad SDL_VIDEO_DRIVER=kmsdrm SDL_AUDIO_DRIVER=alsa
cat > /tmp/g.cmd <<'G'
set pagination off
set confirm off
handle SIGSEGV nostop noprint pass
handle SIGBUS nostop noprint pass
handle SIGUSR1 nostop noprint pass
handle SIGPIPE nostop noprint pass
break GX__DrawDone_8016eab0
run
delete 1
x/48xb 0x40804295C0
watch *(long*)0x40804295C0
watch *(long*)0x40804295E8
commands 2-3
bt 6
x/48xb 0x40804295C0
continue
end
continue
G
timeout -s KILL 120 gdb -q -batch -x /tmp/g.cmd ./WiiCompiled.vgx > /tmp/vgxgdb.log 2>&1
pkill -9 -f WiiCompiled.vgx
sudo systemctl start emulationstation
sleep 4; amixer -q sset Master 0% 2>/dev/null
