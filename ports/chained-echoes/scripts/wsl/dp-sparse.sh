#!/bin/bash
# Acrescenta ao clone parcial do DroidPlay o que a rota Chained Echoes precisa (sem mudar o commit).
set -e
cd ~/sw/droidplay-core
git sparse-checkout list > /tmp/ce-sparse-antes.txt
git sparse-checkout add /dm/tools/ /dm/gfx/ /dm/games/0100713016CCC000/ /dm/games/0100300012F2A000/ /dm/games/profile_guess.py /dm/games/romfs.py /scripts/build_ipa_from_nsp.py
git log -1 --oneline
ls dm/games
ls dm/tools | head -80
