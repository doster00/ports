#!/bin/bash
tr -d '\r' < /mnt/d/Projetos/ports/okko/scripts/post_install.sh > ~/gk/okko/pi.sh
docker run --rm -v ~/gk/okko:/w alpine sh -c 'cd /w/rehearse/roms/ports/okko && GAMEDIR=$PWD GD=$PWD/gamedata; . /w/pi.sh; ls -l lib/libfmod* fmod-lib'
