#!/bin/bash
echo '=== SERVICES ==='
sudo -n systemctl status gow-rg52 emulationstation --no-pager -l | head -55
echo '=== PROCESSES ==='
ps -eo pid,ppid,stat,comm,args | grep -E 'gow|emulationstatio' | grep -v grep
echo '=== GAME LOG ==='
tail -22 /roms/ports/gow-collection-vita/.runs/rg52/log.txt
echo '=== DISPLAY ==='
cat /sys/class/backlight/*/brightness /sys/class/backlight/*/bl_power 2>/dev/null
cat /sys/class/drm/card0-*/status
