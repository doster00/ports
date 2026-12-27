#!/bin/bash
# WSL: profsum.sh <prof-N.txt>: resume o perfil com os simbolos oficiais do Unity 2019.4.32f1
$HOME/gk/target-pmu-armhf/release/pmu-dev profsum "$1" --syms /mnt/d/Projetos/ports/souldiers/donors/unity-2019.4.32f1/Editor/Data/PlaybackEngines/AndroidPlayer/Variations/mono/Release/Symbols/armeabi-v7a
