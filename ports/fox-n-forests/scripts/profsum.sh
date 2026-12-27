#!/bin/bash
# WSL: profsum.sh <prof-N.txt> : resume o perfil com os simbolos oficiais da Unity 5.6.4p2
S=/mnt/d/Projetos/ports/foxnforests/donors/unity-5.6.4p2/Editor/Data/PlaybackEngines/AndroidPlayer/Variations/mono/Release/Symbols/armeabi-v7a
$HOME/gk/target-pmu-armhf/release/pmu-dev profsum "$1" --syms "$S"
