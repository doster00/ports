#!/bin/bash
set -eu
cd /mnt/d/Projetos/claude/leveldevil-work
mkdir -p deps
readelf -d engine/dmengine-arm64 | grep NEEDED
nm -D engine/dmengine-arm64 | grep -E 'glfw|lua|SDL' | head -30 || true
cd deps
apt download libopenal1 libsndio7.0 libasound2t64 libpulse0 libasyncns0 libsndfile1 libflac14 libvorbisenc2 libogg0 libvorbis0a libmpg123-0t64 libopus0 libmp3lame0
for package in *.deb; do dpkg-deb -x "$package" extracted; done
cd ../private-game-data
export LD_LIBRARY_PATH=../deps/extracted/usr/lib/x86_64-linux-gnu
export ALSOFT_DRIVERS=null
timeout 10 ../engine/dmengine-headless-x86_64 --config=project.minimum_log_level=0 --config=sound.use_thread=0 game.projectc
