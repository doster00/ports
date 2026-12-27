#!/bin/bash
# f5-fetch.sh — traz o branch linux-platform do checkout em D: para o clone LF do WSL
set -uo pipefail
W=$HOME/work/psychonauts-nx; cd "$W"
git config core.autocrlf
git status --short | head -20
git fetch /mnt/d/Projetos/ports/psychonauts/upstream/Psychonauts-nx linux-platform:linux-platform 2>&1 | tail -3
git log --oneline -3 linux-platform
git checkout linux-platform 2>&1 | tail -3
git log --oneline -1
file tools/linux/*.sh tools/linux/*.py runtime/linux/*.c | sed 's/,.*//' | head
grep -c $'\r' tools/linux/build_game.py runtime/linux/linux_main.c || true
ls build | head -30
du -sh build game 2>/dev/null
ls ~/work/sysroot-trixie-arm64-psy/usr/lib/aarch64-linux-gnu | grep -Ei 'openal|vorbis|ogg' 
