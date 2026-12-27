#!/bin/bash
cd ~/work/psychonauts-nx
git status --short | head; git log --oneline | head -3
ls build/linux/
cat build/linux/$(ls -t build/linux | head -1)/build.json | head -30
ls build/game-code/ ; ls build/game-code/whole-game-program | head; ls build/game-code/whole-game-program/objects | head -3; ls build/game-code/whole-game-program/objects | wc -l
du -sh build/game-code/whole-game-program/objects
nproc; free -g
aarch64-linux-gnu-gcc --version | head -1; clang --version | head -1
cat tools/linux/a64cc
