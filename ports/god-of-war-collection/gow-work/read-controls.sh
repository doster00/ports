#!/bin/bash
cd /roms/ports/gow-collection-vita || exit
echo '=== OWNED CONTROLS ==='
cat NEXTOSCONTROLLERS.gptk
echo '=== SDL MAP ==='
cat /tmp/gamecontrollerdb.txt 2>/dev/null
echo '=== RUNTIME MAP LOG ==='
grep -Ei 'controller|gamepad|mapping|GPTK|pad.*name|button' .runs/rg52/log.txt | head -24
echo '=== INPUT DEVICES ==='
cat /proc/bus/input/devices | head -65
