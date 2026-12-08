#!/bin/bash
cd ~/sw/droidplay-core
G=/mnt/d/Projetos/ports/torchlight2/gamedata/switch
~/sw/venv-dm/bin/python dm/games/profile_guess.py $G/ExeFS $G/romfs
