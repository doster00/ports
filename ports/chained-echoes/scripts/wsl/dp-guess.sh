#!/bin/bash
export PYTHONPATH=/mnt/d/Projetos/ports/chained-echoes/scripts/pyshim
cd ~/sw/droidplay-core
G=/mnt/d/Projetos/ports/chained-echoes/gamedata/switch
ls $G/ExeFS
python3 dm/games/profile_guess.py $G/ExeFS $G/romfs 2>&1 | tail -120
