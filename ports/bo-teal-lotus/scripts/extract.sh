#!/usr/bin/env bash
set -euo pipefail
dest=/mnt/d/Projetos/ports/bo-teal-lotus
installer=($HOME/Downloads/Bo_path_of_the_teal_lotus_*/setup_*.exe)
test "${#installer[@]}" = 1
innoextract --list "${installer[0]}" > "$dest/experiments/installer-files.txt"
grep -Ei 'GameAssembly|global-metadata|Assembly-CSharp|globalgamemanagers|UnityPlayer|baselib' "$dest/experiments/installer-files.txt" || true
innoextract -d "$dest/gamedata" "${installer[0]}" > "$dest/experiments/extract.log" 2>&1
