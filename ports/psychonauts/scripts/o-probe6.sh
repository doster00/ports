#!/bin/bash
cd ~/work/psychonauts-nx
O=build/game-code/whole-game-program/objects
head -3 $O/function-005ad660.c; grep -m3 include $O/function-005ad660.c
find . -name recomp_types.h -not -path "./build/cache/*" 2>/dev/null | head
