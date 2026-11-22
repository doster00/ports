#!/bin/bash
cd /mnt/d/Projetos/claude/leveldevil-work/private-game-data
export LD_LIBRARY_PATH=../deps/extracted/usr/lib/x86_64-linux-gnu
export ALSOFT_DRIVERS=null
timeout 12 ../engine/custom-x86_64-linux --config=project.minimum_log_level=0 game.projectc > ../headless.log 2>&1
tail -70 ../headless.log
