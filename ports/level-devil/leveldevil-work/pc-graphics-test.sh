#!/bin/bash
cd /mnt/d/Projetos/claude/leveldevil-work
ldd engine/dmengine-x86_64 | grep 'not found'
cd private-game-data
export LD_LIBRARY_PATH=../deps/extracted/usr/lib/x86_64-linux-gnu
export ALSOFT_DRIVERS=null
timeout 15 ../engine/dmengine-x86_64 --config=project.minimum_log_level=0 --config=display.fullscreen=0 --config=display.width=854 --config=display.height=480 --config=graphics.opengl_core_profile_hint=0 --config=graphics.opengl_version_hint=30 game.projectc > ../pc-graphics.log 2>&1
tail -60 ../pc-graphics.log
