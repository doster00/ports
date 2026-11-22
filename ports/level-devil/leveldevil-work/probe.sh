#!/bin/bash
echo '=== DEVICE ==='
hostname
uname -a
cat /etc/os-release
cat /sys/class/graphics/fb0/virtual_size
free -m
echo '=== ACTIVE ==='
ps -eo pid,comm,args | grep -E 'emulationstation|dmengine|weston|retroarch|unity|fifa|mh3' | grep -v grep
echo '=== EXISTING PORT ==='
ls -la /roms/ports/leveldevil /roms/ports/*Devil* 2>/dev/null
tail -100 /roms/ports/leveldevil/log.txt 2>/dev/null
echo '=== TOOLS ==='
command -v gcc g++ python3 weston Xwayland
ls /lib/ld-linux-armhf.so.3 /opt/sdl3-shim /opt/system/Tools/PortMaster/libs/*weston* /opt/tools/PortMaster/libs/*weston* 2>/dev/null
