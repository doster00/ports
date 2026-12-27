#!/bin/bash
set -e
R=~/gk/okko/rehearse/roms/ports
T=~/gk/okko/fmodx; rm -rf $T; mkdir -p $T
tar -xzf ~/gk/okko/game/fmodstudioapi20311android.tar.gz -C $T --wildcards '*/arm64-v8a/libfmod.so' '*/arm64-v8a/libfmodstudio.so' '*/arm64-v8a/libresonanceaudio.so' 2>/dev/null || true
mkdir -p ~/gk/okko/fmod64; find $T -path '*/arm64-v8a/*' -name '*.so' -exec cp -f {} ~/gk/okko/fmod64/ \;
ls -l ~/gk/okko/fmod64; file ~/gk/okko/fmod64/libfmod.so
ls $R
cd $R && tar -cf /mnt/d/Projetos/ports/okko/deploy.tar okko "Okko the Exiled.sh" && ls -l /mnt/d/Projetos/ports/okko/deploy.tar
