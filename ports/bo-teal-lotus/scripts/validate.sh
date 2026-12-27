#!/usr/bin/env bash
set -euo pipefail
port=/mnt/d/Projetos/ports/bo-teal-lotus
work="$HOME/gk/bo-teal-lotus/boteallotus"
for script in "$port"/scripts/*.sh "$work/Bo - Path of the Teal Lotus.sh" "$work/boteallotus/setup/hooks/post_install"; do
    bash -n "$script"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export GAMEDIR="$tmp/port"
export GD="$GAMEDIR/gamedata"
mkdir -p "$GD" "$GAMEDIR/lib" "$tmp/fmod/armeabi-v7a"
source "$port/scripts/post_install.sh"
test -z "$(ls -A "$GAMEDIR/lib")"
printf fixture > "$tmp/fmod/armeabi-v7a/libfmod.so"
printf fixture > "$tmp/fmod/armeabi-v7a/libfmodstudio.so"
tar -czf "$GD/fmodstudioapi20207android.tar.gz" -C "$tmp" fmod
source "$port/scripts/post_install.sh"
cmp "$tmp/fmod/armeabi-v7a/libfmod.so" "$GAMEDIR/lib/libfmod.so"
cmp "$tmp/fmod/armeabi-v7a/libfmodstudio.so" "$GAMEDIR/lib/libfmodstudio.so"
echo "Sintaxe dos scripts e importação FMOD com arquivos de teste: OK."
