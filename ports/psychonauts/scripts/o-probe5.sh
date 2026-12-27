#!/bin/bash
cd ~/work/psychonauts-nx
ls build/game-code/whole-game-program/objects | sed 's/-linux-arm64.*//;s/-aarch64.*//;s/-native.*//' | sort | uniq -c | sort -rn | head -5
ls build/game-code/whole-game-program/objects | grep -v '\.o' | head -5
ls build/game-code/whole-game-program/objects | grep -c '\.c$'
ls -la build/game-code/whole-game-program/objects | head -8
