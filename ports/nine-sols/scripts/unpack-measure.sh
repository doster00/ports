#!/bin/bash
# Desempacota data.unity3d num espelho do jogo (links para o resto) e roda port check de novo.
set -e
G="/mnt/c/Users/usuario/Downloads/Nine Sols (2024)/Nine Sols"
M=~/gk/ninesols-mirror
source ~/gk/venv/bin/activate
cd ~/gk/portmaster-unity
P=~/gk/target-pmu-host/release/pmu
rm -rf "$M"; mkdir -p "$M/NineSols_Data"
for f in "$G"/*; do [ "$(basename "$f")" = NineSols_Data ] || ln -s "$f" "$M/"; done
for f in "$G"/NineSols_Data/*; do b=$(basename "$f"); case $b in data.unity3d|Resources) ;; *) ln -s "$f" "$M/NineSols_Data/";; esac; done
mkdir -p "$M/NineSols_Data/Resources"; for f in "$G"/NineSols_Data/Resources/*; do ln -s "$f" "$M/NineSols_Data/Resources/"; done
time $P unpack --out "$M/NineSols_Data" "$G/NineSols_Data"
ls -la "$M/NineSols_Data" | head -40
du -shL "$M/NineSols_Data"
time $P port check "$M" > /mnt/d/Projetos/ports/ninesols/port-check-unpacked.txt 2>&1
grep -n -E "textures|scenes|warning|screen|graphics" /mnt/d/Projetos/ports/ninesols/port-check-unpacked.txt | head -30
