#!/bin/bash
# WSL: profsum.sh <prof-N.txt> [opções]: resume o perfil com os símbolos do Unity 2019.2.17f1
f=$1; shift; $HOME/gk/target-pmu-armhf/release/pmu-dev profsum "$f" --syms /mnt/d/Projetos/ports/arafell/donors/unity-2019.2.17f1/Editor/Data/PlaybackEngines/AndroidPlayer/Variations/mono/Release/Symbols/armeabi-v7a "$@"
