#!/bin/bash
# Traduz o default.xbe para C++ (saida em ~/hp1/generated).
B=~/hp2/xb; G=~/hp1
( time $B/tools-build/b/xbe_recomp $G/config/game.toml --xdk $B/xbrec/xdk ) > $G/config/recomp.log 2>&1 || echo "xbe_recomp saiu com erro $?"
head -c 5000 $G/config/recomp.log | cut -c1-300; echo ...; tail -n 30 $G/config/recomp.log | cut -c1-400; du -sh $G/generated/game
python3 /mnt/d/Projetos/ports/hp1-xbox/scripts/nativo.py || exit 1
